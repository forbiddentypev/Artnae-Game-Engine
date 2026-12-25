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

    // Resolves configured locations first, then existing conventional folders below the project
    // root (materials/, shaders/, textures/, models/, scenes/, scripts/, src/, terrain/, ...),
    // and finally compatibility defaults that are only created on demand.
    [[nodiscard]] ProjectResourceLocations ResolveProjectLocations(
        const ProjectSettings& settings,
        const std::filesystem::path& projectRoot);

    // Validates the configured CMake root setting syntactically. Empty selects the default
    // <project root>/CMakeLists.txt. A non-empty value must name CMakeLists.txt and is either an
    // absolute path or a project-relative path without parent traversal.
    [[nodiscard]] bool ValidateProjectCMakeRootSetting(
        const std::filesystem::path& path,
        std::string* error = nullptr);

    // Validates a user-selected existing CMakeLists.txt file against a project root and produces
    // the persisted form: project-relative when inside the project, absolute otherwise.
    [[nodiscard]] bool ResolveProjectCMakeRootSelection(
        const std::filesystem::path& projectRoot,
        const std::filesystem::path& candidate,
        std::filesystem::path& outStoredPath,
        std::string* error = nullptr);

    // Resolves the configured CMake root file (or the default <project root>/CMakeLists.txt).
    [[nodiscard]] std::filesystem::path ResolveProjectCMakeRootFile(
        const ProjectSettings& settings,
        const std::filesystem::path& projectRoot);

    // Computes a relative reference from one project-relative file to another without touching disk.
    [[nodiscard]] std::filesystem::path MakeProjectRelativeReference(
        const std::filesystem::path& fromFile,
        const std::filesystem::path& targetFile);
}
