#pragma once

#include "ProjectSettings.h"

#include <filesystem>
#include <string>
#include <string_view>

namespace Mofai
{
    // Resolved project-relative resource locations. Empty Scenes means the project root.
    struct ProjectResourceLocations
    {
        std::filesystem::path Materials;
        std::filesystem::path Shaders;
        std::filesystem::path Textures;
        std::filesystem::path Models;
        std::filesystem::path Scenes;
        std::filesystem::path Scripts;
        std::filesystem::path Terrain;
        std::filesystem::path Build;

        [[nodiscard]] std::filesystem::path ImportedMaterials() const
        {
            return Materials / "imported";
        }
        [[nodiscard]] std::filesystem::path ImportedTextures() const
        {
            return Textures / "imported";
        }
        [[nodiscard]] std::filesystem::path PrimitiveModels() const
        {
            return Models / "primitives";
        }
    };

    // Validates one configured resource directory. Empty values are allowed (automatic).
    // Non-empty values must be project-relative paths without parent traversal.
    [[nodiscard]] bool ValidateProjectResourceDirectory(
        const std::filesystem::path& directory,
        std::string_view label,
        std::string* error = nullptr);

    // Default hidden build directory created inside every Mofai project root.
    inline constexpr const char* DefaultProjectBuildDirectory = ".build";

    // Resolves configured locations first, then existing conventional folders below the project
    // root (materials/, shaders/, textures/, models/, scenes/, scripts/, src/, terrain/, ...),
    // and finally compatibility defaults that are only created on demand.
    // The Build location always resolves to ".build" inside the project root.
    [[nodiscard]] ProjectResourceLocations ResolveProjectLocations(
        const ProjectSettings& settings,
        const std::filesystem::path& projectRoot);

    // Validates that a build directory resolves strictly inside the given project root
    // (rejects empty, ".", parent traversal, absolute paths outside the root, and symlink escapes).
    [[nodiscard]] bool ValidateProjectBuildDirectory(
        const std::filesystem::path& projectRoot,
        const std::filesystem::path& buildDirectory,
        std::filesystem::path& outResolved,
        std::string* error = nullptr);

    // Returns the canonical project-root CMakeLists.txt path.
    [[nodiscard]] std::filesystem::path GetProjectCMakeListsFile(
        const std::filesystem::path& projectRoot);

    // Returns the project's managed build directory (<project root>/.build).
    [[nodiscard]] std::filesystem::path GetProjectBuildDirectory(
        const std::filesystem::path& projectRoot);

    // Computes a relative reference from one project-relative file to another without touching disk.
    [[nodiscard]] std::filesystem::path MakeProjectRelativeReference(
        const std::filesystem::path& fromFile,
        const std::filesystem::path& targetFile);
}
