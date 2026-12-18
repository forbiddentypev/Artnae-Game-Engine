#pragma once

#include <Assets/Assets.h>

#include <filesystem>
#include <string>

namespace Artnae
{
    // Persisted project metadata stored in the .art file at the project root.
    struct ProjectSettings
    {
        AssetId Id;
        std::string Name;
        std::string Version = "0.1.0";
        std::filesystem::path StartupScene;
        std::filesystem::path AssetDatabase = ".artnae/assets.artdb";

        bool operator==(const ProjectSettings&) const = default;
    };
}
