#pragma once

#include "ProjectSettings.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace Mofai
{
    struct ProjectFileData
    {
        ProjectSettings Settings;
        std::filesystem::path FilePath;
        std::filesystem::path Root;

        bool operator==(const ProjectFileData&) const = default;
    };

    // Reads and writes versioned .mofai project files. The project root is always the folder containing the .mofai file.
    class ProjectFile
    {
    public:
        static constexpr std::uint32_t FormatVersion = 1;

        // Loads and validates a .mofai file. On failure outProject remains unchanged.
        [[nodiscard]] static bool Load(
            const std::filesystem::path& filePath,
            ProjectFileData& outProject,
            std::string* error = nullptr);

        // Validates settings and writes the .mofai file atomically through a temporary file with a .bak copy.
        [[nodiscard]] static bool Save(
            const std::filesystem::path& filePath,
            const ProjectSettings& settings,
            std::string* error = nullptr);

        [[nodiscard]] static bool ValidateSettings(
            const ProjectSettings& settings,
            std::string* error = nullptr);

        // Non-empty ASCII letters, digits, spaces, underscores, and hyphens only.
        [[nodiscard]] static bool ValidateProjectName(
            std::string_view name,
            std::string* error = nullptr);

        [[nodiscard]] static bool ValidateProjectVersion(
            std::string_view version,
            std::string* error = nullptr);

        // Requires an existing, empty directory for new project creation.
        [[nodiscard]] static bool ValidateNewProjectLocation(
            const std::filesystem::path& location,
            std::string* error = nullptr);

        // Replaces every space with '-' and appends ".mofai".
        [[nodiscard]] static std::filesystem::path DeriveProjectFileName(std::string_view projectName);
    };
}
