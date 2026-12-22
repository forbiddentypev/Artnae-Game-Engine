#pragma once

#include <Assets/Assets.h>
#include <Math/Math.h>

#include <array>
#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>

namespace Artnae::Editor
{
    enum class PrimitiveType
    {
        Cube,
        Sphere,
        Cylinder,
        Capsule,
        Plane,
        Quad
    };

    inline constexpr std::size_t PrimitiveTypeCount = 6;
    inline constexpr std::array<PrimitiveType, PrimitiveTypeCount> PrimitiveTypes{
        PrimitiveType::Cube,
        PrimitiveType::Sphere,
        PrimitiveType::Cylinder,
        PrimitiveType::Capsule,
        PrimitiveType::Plane,
        PrimitiveType::Quad
    };

    // Label shown in the object-creation window.
    [[nodiscard]] std::string_view GetPrimitiveDisplayName(PrimitiveType type) noexcept;
    // Base entity and generated model file name.
    [[nodiscard]] std::string_view GetPrimitiveDefaultName(PrimitiveType type) noexcept;
    // Default local-space placement so unit-sized solids rest on the ground plane.
    [[nodiscard]] Math::Vector3 GetPrimitiveDefaultPosition(PrimitiveType type) noexcept;

    // Builds a triangulated Wavefront OBJ for a unit primitive centered on the origin.
    [[nodiscard]] std::string GeneratePrimitiveObj(PrimitiveType type);

    // Ensures and validates the shared default material and shaders under a project root.
    [[nodiscard]] bool EnsureDefaultPrimitiveMaterial(
        AssetRegistry& registry,
        AssetId& outMaterial,
        std::string* error = nullptr);

    struct PrimitiveAssetIds
    {
        AssetId Model;
        AssetId Material;
    };

    // Lazily creates the requested primitive's OBJ plus the shared default lit shader and material
    // below the registry root, refreshes and saves the asset database, validates the assets through
    // ResourceManager, and returns their persistent AssetIds. Existing files are left untouched.
    [[nodiscard]] bool EnsurePrimitiveAssets(
        AssetRegistry& registry,
        PrimitiveType type,
        PrimitiveAssetIds& outAssets,
        std::string* error = nullptr);
}
