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

namespace Artnae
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
    };

    struct MeshData
    {
        std::vector<ResourceVertex> Vertices;
        std::vector<std::uint32_t> Indices;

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
        ShaderData Shader;
        std::shared_ptr<TextureData> Texture;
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
        // Static meshes without skinning, in source order.
        std::vector<MeshData> Meshes;
        // Skinned meshes in source order. MeshIndex in a skinned mesh component indexes this vector.
        std::vector<SkinnedMeshData> SkinnedMeshes;
        Skeleton Rig;
        std::vector<AnimationClip> Animations;

        [[nodiscard]] bool IsValid() const noexcept
        {
            return !Meshes.empty() || !SkinnedMeshes.empty();
        }
    };
}
