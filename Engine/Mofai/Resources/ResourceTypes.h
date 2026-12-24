#pragma once

#include <Animation/Animation.h>
#include <Assets/Assets.h>
#include <Math/Math.h>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace Mofai
{
    enum class ResourceType : std::uint8_t
    {
        Unknown,
        Mesh,
        Texture,
        Shader,
        Material,
        AudioClip,
        Model
    };

    [[nodiscard]] constexpr std::string_view ResourceTypeToString(ResourceType type) noexcept
    {
        switch (type)
        {
            case ResourceType::Unknown: return "unknown";
            case ResourceType::Mesh: return "mesh";
            case ResourceType::Texture: return "texture";
            case ResourceType::Shader: return "shader";
            case ResourceType::Material: return "material";
            case ResourceType::AudioClip: return "audio";
            case ResourceType::Model: return "model";
        }
        return "unknown";
    }

    // Runtime resource token. Type identifies the cached payload, Id is unique per ResourceManager.
    struct ResourceHandle
    {
        std::uint64_t Id = 0;
        ResourceType Type = ResourceType::Unknown;

        [[nodiscard]] explicit operator bool() const noexcept { return Id != 0; }
        friend bool operator==(ResourceHandle, ResourceHandle) noexcept = default;
    };

    struct ResourceVertex
    {
        Math::Vector3 Position{0.0f};
        Math::Vector4 Color{1.0f, 1.0f, 1.0f, 1.0f};
        Math::Vector2 TexCoord{0.0f};
        // Zero normal/tangent/bitangent values indicate that the source format did not provide them.
        Math::Vector3 Normal{0.0f};
        Math::Vector3 Tangent{0.0f};
        Math::Vector3 Bitangent{0.0f};
    };

    struct TextureReference
    {
        std::string Semantic;
        std::string Path;
        std::uint32_t UVIndex = 0;
        // Embedded model textures are captured during import so the asset pipeline does not
        // depend on the source tool leaving extracted files on disk. EmbeddedData holds either
        // the original encoded image bytes (EmbeddedFormat = png/jpg/...) or tightly packed
        // RGBA8 pixels (EmbeddedFormat = raw_rgba8) when EmbeddedWidth/Height are set.
        std::string EmbeddedFormat;
        int EmbeddedWidth = 0;
        int EmbeddedHeight = 0;
        std::vector<std::uint8_t> EmbeddedData;

        [[nodiscard]] bool IsEmbedded() const noexcept
        {
            return !EmbeddedFormat.empty() || !EmbeddedData.empty();
        }
    };

    // Format-independent material description imported from a source model.
    struct ModelMaterial
    {
        std::string Name;
        Math::Vector4 BaseColor{1.0f, 1.0f, 1.0f, 1.0f};
        Math::Vector4 EmissiveColor{0.0f, 0.0f, 0.0f, 1.0f};
        Math::Vector4 SpecularColor{0.0f, 0.0f, 0.0f, 1.0f};
        float Shininess = 0.0f;
        float Opacity = 1.0f;
        float Metallic = 0.0f;
        float Roughness = 1.0f;
        std::vector<TextureReference> Textures;
    };

    // Imported scene node hierarchy. Parent is an index into ModelData::Nodes, or -1 for the root.
    struct ModelNode
    {
        std::string Name;
        int Parent = -1;
        Transform LocalTransform;
    };

    struct MeshData
    {
        std::vector<ResourceVertex> Vertices;
        std::vector<std::uint32_t> Indices;
        // Accumulated world transform of the scene node that references this mesh.
        Transform NodeTransform;
        int NodeIndex = -1;
        int MaterialIndex = -1;

        [[nodiscard]] bool IsValid() const noexcept { return !Vertices.empty() && !Indices.empty(); }
    };

    struct TextureData
    {
        int Width = 0;
        int Height = 0;
        std::vector<std::uint8_t> Rgba;

        [[nodiscard]] bool IsValid() const noexcept
        {
            return Width > 0 && Height > 0 &&
                Rgba.size() == static_cast<std::size_t>(Width) * static_cast<std::size_t>(Height) * 4u;
        }
    };

    struct ShaderData
    {
        std::string VertexSource;
        std::string FragmentSource;

        [[nodiscard]] bool IsValid() const noexcept
        {
            return !VertexSource.empty() || !FragmentSource.empty();
        }
    };

    struct MaterialData
    {
        Math::Vector4 Tint{1.0f, 1.0f, 1.0f, 1.0f};
        Math::Vector4 Emissive{0.0f, 0.0f, 0.0f, 1.0f};
        ShaderData Shader;
        std::shared_ptr<TextureData> Texture;
        std::shared_ptr<TextureData> NormalMap;
        float Metallic = 0.0f;
        float Roughness = 1.0f;
        float Opacity = 1.0f;
        std::filesystem::path SourcePath;

        [[nodiscard]] bool IsValid() const noexcept { return Shader.IsValid(); }
    };

    // Decoded PCM audio, normalized to signed 16-bit samples.
    struct AudioData
    {
        int SampleRate = 0;
        int Channels = 0;
        std::vector<std::int16_t> Samples;

        [[nodiscard]] bool IsValid() const noexcept
        {
            return SampleRate > 0 && (Channels == 1 || Channels == 2) && !Samples.empty() &&
                Samples.size() % static_cast<std::size_t>(Channels) == 0;
        }
    };

    struct SkinnedMeshData
    {
        MeshData Mesh;
        std::vector<Math::Vector3> BindPositions;
        std::vector<SkinInfluence> Influences;

        [[nodiscard]] bool IsValid() const noexcept
        {
            return Mesh.IsValid() && BindPositions.size() == Mesh.Vertices.size() &&
                Influences.size() == Mesh.Vertices.size();
        }
    };

    struct ModelData
    {
        // Static mesh instances without skinning, in scene traversal order.
        std::vector<MeshData> Meshes;
        // Skinned mesh instances in scene traversal order. MeshIndex in a skinned mesh component indexes this vector.
        std::vector<SkinnedMeshData> SkinnedMeshes;
        // Complete imported node hierarchy (root first) and material table.
        std::vector<ModelNode> Nodes;
        std::vector<ModelMaterial> Materials;
        Skeleton Rig;
        std::vector<AnimationClip> Animations;

        [[nodiscard]] bool IsValid() const noexcept
        {
            return !Meshes.empty() || !SkinnedMeshes.empty();
        }
    };
}
