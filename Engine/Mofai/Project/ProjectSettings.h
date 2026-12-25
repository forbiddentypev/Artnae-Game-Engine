#pragma once

#include <Assets/Assets.h>

#include <filesystem>
#include <string>

namespace Mofai
{
    // Persisted project metadata stored in the .mofai file at the project root.
    // Resource location fields are optional: an empty value selects an existing matching
    // project folder when present, or the documented default used only when a resource is
    // actually generated. Project creation never pre-creates these folders.
    struct ProjectSettings
    {
        AssetId Id;
        std::string Name;
        std::string Version = "0.1.0";
        std::filesystem::path StartupScene;
        std::filesystem::path AssetDatabase = ".mofai/assets.artdb";

        std::filesystem::path MaterialsDirectory;
        std::filesystem::path ShadersDirectory;
        std::filesystem::path TexturesDirectory;
        std::filesystem::path ModelsDirectory;
        std::filesystem::path ScenesDirectory;
        std::filesystem::path ScriptsDirectory;
        std::filesystem::path TerrainDirectory;
        std::filesystem::path BuildDirectory;
        // Optional path to the CMakeLists.txt used by Build. Empty keeps the default
        // <project root>/CMakeLists.txt behavior. Relative paths are resolved from the project root.
        std::filesystem::path CMakeRoot;
        // Optional CMake build configuration (for example Debug, Release, or a custom config).
        // Empty uses the CMake project's default configuration.
        std::string BuildConfiguration;

        bool operator==(const ProjectSettings&) const = default;
    };
}
