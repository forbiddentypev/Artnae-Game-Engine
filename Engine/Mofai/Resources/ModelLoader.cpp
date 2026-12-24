#include "ModelLoader.h"

#include <assimp/Importer.hpp>
#include <assimp/material.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <functional>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

namespace Mofai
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

        void SetError(std::string* error, const std::string& message)
        {
            if (error)
                *error = message;
        }

        std::string LowercaseExtension(const std::filesystem::path& path)
        {
            std::string extension = path.extension().string();
            std::transform(extension.begin(), extension.end(), extension.begin(),
                [](unsigned char character) { return static_cast<char>(std::tolower(character)); });
            return extension;
        }

        bool IsSupportedModelExtension(std::string_view extension)
        {
            return extension == ".obj" || extension == ".fbx" || extension == ".gltf" ||
                extension == ".glb" || extension == ".dae" || extension == ".stl" ||
                extension == ".ply" || extension == ".3ds";
        }

        Math::Vector4 ToColor(const aiColor4D& color)
        {
            return {color.r, color.g, color.b, color.a};
        }

        Math::Vector4 ToColor(const aiColor3D& color, float alpha = 1.0f)
        {
            return {color.r, color.g, color.b, alpha};
        }

        std::string_view TextureSemantic(aiTextureType type) noexcept
        {
            switch (type)
            {
                case aiTextureType_DIFFUSE: return "diffuse";
                case aiTextureType_SPECULAR: return "specular";
                case aiTextureType_AMBIENT: return "ambient";
                case aiTextureType_EMISSIVE: return "emissive";
                case aiTextureType_HEIGHT: return "height";
                case aiTextureType_NORMALS: return "normal";
                case aiTextureType_SHININESS: return "shininess";
                case aiTextureType_OPACITY: return "opacity";
                case aiTextureType_DISPLACEMENT: return "displacement";
                case aiTextureType_LIGHTMAP: return "lightmap";
                case aiTextureType_REFLECTION: return "reflection";
                case aiTextureType_BASE_COLOR: return "base_color";
                case aiTextureType_NORMAL_CAMERA: return "normal_camera";
                case aiTextureType_EMISSION_COLOR: return "emission_color";
                case aiTextureType_METALNESS: return "metallic";
                case aiTextureType_DIFFUSE_ROUGHNESS: return "roughness";
                case aiTextureType_AMBIENT_OCCLUSION: return "occlusion";
                case aiTextureType_UNKNOWN: return "unknown";
                case aiTextureType_SHEEN: return "sheen";
                case aiTextureType_CLEARCOAT: return "clearcoat";
                case aiTextureType_TRANSMISSION: return "transmission";
                case aiTextureType_GLTF_METALLIC_ROUGHNESS: return "metallic_roughness";
                default: return "texture";
            }
        }

        std::string NormalizeFormatHint(const char* hint)
        {
            std::string format = hint ? std::string{hint} : std::string{};
            format.erase(std::find(format.begin(), format.end(), '\0'), format.end());
            std::transform(format.begin(), format.end(), format.begin(),
                [](unsigned char character) { return static_cast<char>(std::tolower(character)); });
            return format;
        }

        ModelMaterial LoadMaterial(const aiMaterial& source, unsigned int index, const aiScene* scene)
        {
            ModelMaterial material;
            aiString name;
            if (source.Get(AI_MATKEY_NAME, name) == AI_SUCCESS && name.length > 0)
                material.Name = name.C_Str();
            else
                material.Name = "Material " + std::to_string(index);

            aiColor4D baseColor{};
            aiColor3D color{};
            if (aiGetMaterialColor(&source, AI_MATKEY_BASE_COLOR, &baseColor) == AI_SUCCESS)
                material.BaseColor = ToColor(baseColor);
            else if (source.Get(AI_MATKEY_COLOR_DIFFUSE, color) == AI_SUCCESS)
                material.BaseColor = ToColor(color);

            if (source.Get(AI_MATKEY_COLOR_EMISSIVE, color) == AI_SUCCESS)
                material.EmissiveColor = ToColor(color);
            if (source.Get(AI_MATKEY_COLOR_SPECULAR, color) == AI_SUCCESS)
                material.SpecularColor = ToColor(color);

            float value = 0.0f;
            if (aiGetMaterialFloat(&source, AI_MATKEY_OPACITY, &value) == AI_SUCCESS && std::isfinite(value))
                material.Opacity = std::clamp(value, 0.0f, 1.0f);
            if (aiGetMaterialFloat(&source, AI_MATKEY_SHININESS, &value) == AI_SUCCESS && std::isfinite(value))
                material.Shininess = value;
            if (aiGetMaterialFloat(&source, AI_MATKEY_METALLIC_FACTOR, &value) == AI_SUCCESS && std::isfinite(value))
                material.Metallic = value;
            if (aiGetMaterialFloat(&source, AI_MATKEY_ROUGHNESS_FACTOR, &value) == AI_SUCCESS && std::isfinite(value))
                material.Roughness = value;

            for (int typeValue = aiTextureType_DIFFUSE; typeValue <= AI_TEXTURE_TYPE_MAX; ++typeValue)
            {
                const aiTextureType type = static_cast<aiTextureType>(typeValue);
                const unsigned int count = source.GetTextureCount(type);
                for (unsigned int textureIndex = 0; textureIndex < count; ++textureIndex)
                {
                    aiString path;
                    unsigned int uvIndex = 0;
                    if (source.GetTexture(type, textureIndex, &path, nullptr, &uvIndex) != AI_SUCCESS ||
                        path.length == 0)
                        continue;
                    TextureReference reference;
                    reference.Semantic = std::string{TextureSemantic(type)};
                    reference.Path = path.C_Str();
                    reference.UVIndex = uvIndex;
                    const aiTexture* embedded = scene ? scene->GetEmbeddedTexture(path.C_Str()) : nullptr;
                    if (embedded)
                    {
                        if (embedded->mHeight == 0)
                        {
                            reference.EmbeddedFormat = NormalizeFormatHint(embedded->achFormatHint);
                            if (embedded->pcData && embedded->mWidth > 0)
                            {
                                const auto* bytes = reinterpret_cast<const std::uint8_t*>(embedded->pcData);
                                reference.EmbeddedData.assign(bytes, bytes + embedded->mWidth);
                            }
                            if (reference.EmbeddedFormat.empty() && !reference.EmbeddedData.empty())
                            {
                                const auto& data = reference.EmbeddedData;
                                if (data.size() >= 8 && data[0] == 0x89 && data[1] == 'P' &&
                                    data[2] == 'N' && data[3] == 'G')
                                    reference.EmbeddedFormat = "png";
                                else if (data.size() >= 3 && data[0] == 0xFF &&
                                    data[1] == 0xD8 && data[2] == 0xFF)
                                    reference.EmbeddedFormat = "jpg";
                                else
                                    reference.EmbeddedFormat = "bin";
                            }
                        }
                        else if (embedded->pcData && embedded->mWidth > 0 && embedded->mHeight > 0)
                        {
                            const std::size_t pixelCount =
                                static_cast<std::size_t>(embedded->mWidth) *
                                static_cast<std::size_t>(embedded->mHeight);
                            reference.EmbeddedFormat = "raw_rgba8";
                            reference.EmbeddedWidth = static_cast<int>(embedded->mWidth);
                            reference.EmbeddedHeight = static_cast<int>(embedded->mHeight);
                            reference.EmbeddedData.resize(pixelCount * 4u);
                            for (std::size_t pixel = 0; pixel < pixelCount; ++pixel)
                            {
                                const aiTexel& texel = embedded->pcData[pixel];
                                reference.EmbeddedData[pixel * 4u + 0u] = texel.r;
                                reference.EmbeddedData[pixel * 4u + 1u] = texel.g;
                                reference.EmbeddedData[pixel * 4u + 2u] = texel.b;
                                reference.EmbeddedData[pixel * 4u + 3u] = texel.a;
                            }
                        }
                    }
                    material.Textures.push_back(std::move(reference));
                }
            }
            return material;
        }
    }

    bool LoadModelFile(const std::filesystem::path& path, ModelData& outModel, std::string* error)
    {
        outModel = {};
        if (path.empty())
        {
            SetError(error, "Could not import model: the file path is empty.");
            return false;
        }
        const std::string extension = LowercaseExtension(path);
        if (!IsSupportedModelExtension(extension))
        {
            SetError(error, "Could not import model '" + path.string() +
                "': unsupported model format '" + (extension.empty() ? std::string{"(none)"} : extension) +
                "'. Supported formats: .3ds, .dae, .fbx, .glb, .gltf, .obj, .ply, .stl.");
            return false;
        }
        std::error_code filesystemError;
        if (!std::filesystem::is_regular_file(path, filesystemError) || filesystemError)
        {
            SetError(error, "Could not import model '" + path.string() + "': the file does not exist or is not a regular file.");
            return false;
        }
        Assimp::Importer importer;
        const aiScene* scene = importer.ReadFile(
            path.string(),
            aiProcess_Triangulate | aiProcess_GenSmoothNormals | aiProcess_CalcTangentSpace |
                aiProcess_JoinIdenticalVertices | aiProcess_FlipUVs |
                aiProcess_SortByPType | aiProcess_ValidateDataStructure);
        if (!scene || !scene->mRootNode || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE))
        {
            const char* reason = importer.GetErrorString();
            SetError(error, "Could not import model '" + path.string() + "': " +
                (reason && *reason ? reason : "unknown Assimp error"));
            return false;
        }

        // Preserve the imported material table before reading meshes.
        outModel.Materials.reserve(scene->mNumMaterials);
        for (unsigned int materialIndex = 0; materialIndex < scene->mNumMaterials; ++materialIndex)
        {
            if (scene->mMaterials && scene->mMaterials[materialIndex])
                outModel.Materials.push_back(LoadMaterial(*scene->mMaterials[materialIndex], materialIndex, scene));
            else
            {
                ModelMaterial fallback;
                fallback.Name = "Material " + std::to_string(materialIndex);
                outModel.Materials.push_back(std::move(fallback));
            }
        }

        // Preserve the full scene node hierarchy and collect every mesh placement.
        struct MeshInstance
        {
            unsigned int SourceMesh = 0;
            int NodeIndex = -1;
            Math::Matrix4 WorldTransform{1.0f};
        };
        std::vector<MeshInstance> meshInstances;
        std::vector<bool> meshReferenced(scene->mNumMeshes, false);
        std::function<void(const aiNode*, int, const Math::Matrix4&)> visitNodes =
            [&](const aiNode* node, int parentNode, const Math::Matrix4& parentWorld) {
                const Math::Matrix4 local = ToMatrix(node->mTransformation);
                const Math::Matrix4 world = parentWorld * local;
                ModelNode modelNode;
                modelNode.Name = node->mName.C_Str();
                if (modelNode.Name.empty())
                    modelNode.Name = "Node " + std::to_string(outModel.Nodes.size());
                modelNode.Parent = parentNode;
                modelNode.LocalTransform = TransformFromMatrix(local);
                const int nodeIndex = static_cast<int>(outModel.Nodes.size());
                outModel.Nodes.push_back(std::move(modelNode));

                for (unsigned int meshSlot = 0; meshSlot < node->mNumMeshes; ++meshSlot)
                {
                    const unsigned int sourceMesh = node->mMeshes[meshSlot];
                    if (sourceMesh >= scene->mNumMeshes)
                        continue;
                    meshReferenced[sourceMesh] = true;
                    meshInstances.push_back({sourceMesh, nodeIndex, world});
                }
                for (unsigned int childIndex = 0; childIndex < node->mNumChildren; ++childIndex)
                    visitNodes(node->mChildren[childIndex], nodeIndex, world);
            };
        visitNodes(scene->mRootNode, -1, Math::Matrix4{1.0f});
        for (unsigned int sourceMesh = 0; sourceMesh < scene->mNumMeshes; ++sourceMesh)
        {
            if (!meshReferenced[sourceMesh])
                meshInstances.push_back({sourceMesh, -1, Math::Matrix4{1.0f}});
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
                    const int added = outModel.Rig.AddBone(name, parentBone, TransformFromMatrix(ToMatrix(node->mTransformation)), inverseBind);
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

        for (const MeshInstance& instance : meshInstances)
        {
            const aiMesh* mesh = scene->mMeshes[instance.SourceMesh];
            if (mesh->mNumVertices == 0 || mesh->mNumFaces == 0)
                continue;

            MeshData meshData;
            meshData.NodeIndex = instance.NodeIndex;
            if (meshData.NodeIndex >= 0)
                meshData.NodeTransform = TransformFromMatrix(instance.WorldTransform);
            if (mesh->mMaterialIndex < outModel.Materials.size())
                meshData.MaterialIndex = static_cast<int>(mesh->mMaterialIndex);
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
                if (mesh->HasNormals())
                {
                    const aiVector3D& normal = mesh->mNormals[vertexIndex];
                    vertex.Normal = {normal.x, normal.y, normal.z};
                }
                if (mesh->HasTangentsAndBitangents())
                {
                    const aiVector3D& tangent = mesh->mTangents[vertexIndex];
                    const aiVector3D& bitangent = mesh->mBitangents[vertexIndex];
                    vertex.Tangent = {tangent.x, tangent.y, tangent.z};
                    vertex.Bitangent = {bitangent.x, bitangent.y, bitangent.z};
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
