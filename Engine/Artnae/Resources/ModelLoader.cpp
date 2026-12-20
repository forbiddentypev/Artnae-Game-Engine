#include "ModelLoader.h"

#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <unordered_map>
#include <unordered_set>

namespace Artnae
{
    namespace
    {
        Math::Matrix4 ToMatrix(const aiMatrix4x4& matrix)
        {
            return Math::Matrix4(
                matrix.a1, matrix.b1, matrix.c1, matrix.d1,
                matrix.a2, matrix.b2, matrix.c2, matrix.d2,
                matrix.a3, matrix.b3, matrix.c3, matrix.d3,
                matrix.a4, matrix.b4, matrix.c4, matrix.d4);
        }

        Transform ToTransform(const aiMatrix4x4& matrix)
        {
            aiVector3D scaling;
            aiQuaternion rotation;
            aiVector3D position;
            matrix.Decompose(scaling, rotation, position);
            Transform transform;
            transform.Position = {position.x, position.y, position.z};
            transform.Rotation = glm::normalize(Math::Quaternion(rotation.w, rotation.x, rotation.y, rotation.z));
            transform.Scale = {scaling.x, scaling.y, scaling.z};
            return transform;
        }

        void SetError(std::string* error, const std::string& message)
        {
            if (error)
                *error = message;
        }
    }

    bool LoadModelFile(const std::filesystem::path& path, ModelData& outModel, std::string* error)
    {
        outModel = {};
        Assimp::Importer importer;
        const aiScene* scene = importer.ReadFile(
            path.string(),
            aiProcess_Triangulate | aiProcess_JoinIdenticalVertices | aiProcess_FlipUVs |
                aiProcess_SortByPType | aiProcess_ValidateDataStructure);
        if (!scene || !scene->mRootNode || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE))
        {
            const char* reason = importer.GetErrorString();
            SetError(error, "Could not import model '" + path.string() + "': " +
                (reason && *reason ? reason : "unknown Assimp error"));
            return false;
        }

        // Collect bone names and their inverse bind matrices from all meshes.
        std::unordered_set<std::string> boneNames;
        std::unordered_map<std::string, Math::Matrix4> inverseBindMatrices;
        for (unsigned int meshIndex = 0; meshIndex < scene->mNumMeshes; ++meshIndex)
        {
            const aiMesh* mesh = scene->mMeshes[meshIndex];
            for (unsigned int boneIndex = 0; boneIndex < mesh->mNumBones; ++boneIndex)
            {
                const aiBone* bone = mesh->mBones[boneIndex];
                const std::string name = bone->mName.C_Str();
                if (name.empty())
                    continue;
                boneNames.insert(name);
                inverseBindMatrices.emplace(name, ToMatrix(bone->mOffsetMatrix));
            }
        }

        std::unordered_map<std::string, int> boneIndexByName;
        if (!boneNames.empty())
        {
            std::function<void(const aiNode*, int)> visit = [&](const aiNode* node, int parentBone) {
                int currentBone = parentBone;
                const std::string name = node->mName.C_Str();
                if (boneNames.find(name) != boneNames.end() && boneIndexByName.find(name) == boneIndexByName.end())
                {
                    const auto inverse = inverseBindMatrices.find(name);
                    const Math::Matrix4 inverseBind = inverse != inverseBindMatrices.end()
                        ? inverse->second
                        : Math::Matrix4{1.0f};
                    const int added = outModel.Rig.AddBone(name, parentBone, ToTransform(node->mTransformation), inverseBind);
                    if (added >= 0)
                    {
                        boneIndexByName.emplace(name, added);
                        currentBone = added;
                    }
                }
                for (unsigned int childIndex = 0; childIndex < node->mNumChildren; ++childIndex)
                    visit(node->mChildren[childIndex], currentBone);
            };
            visit(scene->mRootNode, -1);

            // Rare case: a skin references a bone that is absent from the visible node tree.
            for (const std::string& name : boneNames)
            {
                if (boneIndexByName.find(name) == boneIndexByName.end())
                {
                    const Math::Matrix4 inverseBind = inverseBindMatrices.at(name);
                    const int added = outModel.Rig.AddBone(name, -1, {}, inverseBind);
                    if (added >= 0)
                        boneIndexByName.emplace(name, added);
                }
            }
        }

        for (unsigned int meshIndex = 0; meshIndex < scene->mNumMeshes; ++meshIndex)
        {
            const aiMesh* mesh = scene->mMeshes[meshIndex];
            if (mesh->mNumVertices == 0 || mesh->mNumFaces == 0)
                continue;

            MeshData meshData;
            meshData.Vertices.resize(mesh->mNumVertices);
            for (unsigned int vertexIndex = 0; vertexIndex < mesh->mNumVertices; ++vertexIndex)
            {
                ResourceVertex& vertex = meshData.Vertices[vertexIndex];
                const aiVector3D& position = mesh->mVertices[vertexIndex];
                vertex.Position = {position.x, position.y, position.z};
                if (mesh->HasVertexColors(0))
                {
                    const aiColor4D& color = mesh->mColors[0][vertexIndex];
                    vertex.Color = {color.r, color.g, color.b, color.a};
                }
                if (mesh->HasTextureCoords(0))
                {
                    const aiVector3D& uv = mesh->mTextureCoords[0][vertexIndex];
                    vertex.TexCoord = {uv.x, uv.y};
                }
            }

            for (unsigned int faceIndex = 0; faceIndex < mesh->mNumFaces; ++faceIndex)
            {
                const aiFace& face = mesh->mFaces[faceIndex];
                if (face.mNumIndices != 3)
                    continue;
                bool valid = true;
                for (unsigned int corner = 0; corner < 3; ++corner)
                {
                    if (face.mIndices[corner] >= mesh->mNumVertices)
                    {
                        valid = false;
                        break;
                    }
                }
                if (!valid)
                    continue;
                for (unsigned int corner = 0; corner < 3; ++corner)
                    meshData.Indices.push_back(face.mIndices[corner]);
            }
            if (meshData.Indices.empty())
                continue;

            bool hasSkin = mesh->mNumBones > 0 && !boneIndexByName.empty();
            if (hasSkin)
            {
                SkinnedMeshData skinned;
                skinned.BindPositions.resize(meshData.Vertices.size());
                for (std::size_t vertexIndex = 0; vertexIndex < meshData.Vertices.size(); ++vertexIndex)
                    skinned.BindPositions[vertexIndex] = meshData.Vertices[vertexIndex].Position;
                skinned.Influences.resize(meshData.Vertices.size());

                std::size_t assignedBones = 0;
                for (unsigned int sourceBone = 0; sourceBone < mesh->mNumBones; ++sourceBone)
                {
                    const aiBone* bone = mesh->mBones[sourceBone];
                    const auto boneLookup = boneIndexByName.find(bone->mName.C_Str());
                    if (boneLookup == boneIndexByName.end())
                        continue;
                    assignedBones++;
                    for (unsigned int weightIndex = 0; weightIndex < bone->mNumWeights; ++weightIndex)
                    {
                        const aiVertexWeight& weight = bone->mWeights[weightIndex];
                        if (weight.mVertexId >= skinned.Influences.size() || !(weight.mWeight > 0.0f))
                            continue;
                        SkinInfluence& influence = skinned.Influences[weight.mVertexId];
                        int target = -1;
                        for (int slot = 0; slot < 4; ++slot)
                        {
                            if (influence.Bones[slot] < 0)
                            {
                                target = slot;
                                break;
                            }
                        }
                        if (target < 0)
                        {
                            int smallest = 0;
                            for (int slot = 1; slot < 4; ++slot)
                            {
                                if (influence.Weights[slot] < influence.Weights[smallest])
                                    smallest = slot;
                            }
                            if (influence.Weights[smallest] < weight.mWeight)
                                target = smallest;
                        }
                        if (target >= 0)
                        {
                            influence.Bones[target] = boneLookup->second;
                            influence.Weights[target] = weight.mWeight;
                        }
                    }
                }

                if (assignedBones > 0)
                {
                    skinned.Mesh = std::move(meshData);
                    outModel.SkinnedMeshes.push_back(std::move(skinned));
                }
                else
                {
                    outModel.Meshes.push_back(std::move(meshData));
                }
            }
            else
            {
                outModel.Meshes.push_back(std::move(meshData));
            }
        }

        for (unsigned int animationIndex = 0; animationIndex < scene->mNumAnimations; ++animationIndex)
        {
            const aiAnimation* animation = scene->mAnimations[animationIndex];
            const double ticksPerSecond = animation->mTicksPerSecond > 0.0 ? animation->mTicksPerSecond : 1.0;
            AnimationClip clip;
            clip.Name = animation->mName.C_Str();
            if (clip.Name.empty())
                clip.Name = "Animation" + std::to_string(animationIndex);
            clip.Duration = static_cast<float>(animation->mDuration / ticksPerSecond);

            for (unsigned int channelIndex = 0; channelIndex < animation->mNumChannels; ++channelIndex)
            {
                const aiNodeAnim* nodeAnimation = animation->mChannels[channelIndex];
                const auto boneLookup = boneIndexByName.find(nodeAnimation->mNodeName.C_Str());
                if (boneLookup == boneIndexByName.end())
                    continue;
                BoneAnimationChannel channel;
                channel.Bone = boneLookup->second;
                channel.Positions.reserve(nodeAnimation->mNumPositionKeys);
                for (unsigned int key = 0; key < nodeAnimation->mNumPositionKeys; ++key)
                {
                    const aiVectorKey& source = nodeAnimation->mPositionKeys[key];
                    channel.Positions.push_back({
                        static_cast<float>(source.mTime / ticksPerSecond),
                        Math::Vector3{source.mValue.x, source.mValue.y, source.mValue.z}
                    });
                }
                channel.Rotations.reserve(nodeAnimation->mNumRotationKeys);
                for (unsigned int key = 0; key < nodeAnimation->mNumRotationKeys; ++key)
                {
                    const aiQuatKey& source = nodeAnimation->mRotationKeys[key];
                    Math::Quaternion rotation(source.mValue.w, source.mValue.x, source.mValue.y, source.mValue.z);
                    if (glm::dot(rotation, rotation) > 0.0f)
                        rotation = glm::normalize(rotation);
                    else
                        rotation = Math::Quaternion{1.0f, 0.0f, 0.0f, 0.0f};
                    channel.Rotations.push_back({static_cast<float>(source.mTime / ticksPerSecond), rotation});
                }
                channel.Scales.reserve(nodeAnimation->mNumScalingKeys);
                for (unsigned int key = 0; key < nodeAnimation->mNumScalingKeys; ++key)
                {
                    const aiVectorKey& source = nodeAnimation->mScalingKeys[key];
                    channel.Scales.push_back({
                        static_cast<float>(source.mTime / ticksPerSecond),
                        Math::Vector3{source.mValue.x, source.mValue.y, source.mValue.z}
                    });
                }
                clip.Channels.push_back(std::move(channel));
            }

            AnimationSystem::NormalizeClip(clip);
            outModel.Animations.push_back(std::move(clip));
        }

        if (!outModel.IsValid())
        {
            SetError(error, "Model '" + path.string() + "' contains no renderable meshes.");
            return false;
        }
        if (error)
            error->clear();
        return true;
    }
}
