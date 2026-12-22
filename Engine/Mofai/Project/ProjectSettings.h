#pragma once

#include <Assets/Assets.h>

#include <filesystem>
#include <string>

namespace Mofai
{
    // Persisted project metadata stored in the .mofai file at the project root.
    struct ProjectSettings
    {
        AssetId Id;
        std::string Name;
        std::string Version = "0.1.0";
        std::filesystem::path StartupScene;
        std::filesystem::path AssetDatabase = ".mofai/assets.artdb";

        bool operator==(const ProjectSettings&) const = default;
    };
}
