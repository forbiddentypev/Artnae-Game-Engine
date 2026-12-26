#pragma once

#include "Project.h"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace Mofai
{
    // Optional project creation choices. Empty resource locations keep automatic detection/defaults;
    // no resource folders are pre-created. GenerateCppCMakeProject additionally writes CMakeLists.txt
    // and a minimal source entry point using the resolved script/build locations.
    struct ProjectCreationOptions
    {
        std::filesystem::path MaterialsDirectory;
        std::filesystem::path ShadersDirectory;
        std::filesystem::path TexturesDirectory;
        std::filesystem::path ModelsDirectory;
        std::filesystem::path ScenesDirectory;
        std::filesystem::path ScriptsDirectory;
        std::filesystem::path TerrainDirectory;
        std::filesystem::path BuildDirectory;
        // Optional CMake build configuration passed to configure/build.
        std::string BuildConfiguration;
        bool GenerateCppCMakeProject = false;

        bool operator==(const ProjectCreationOptions&) const = default;
    };

    struct ProjectOpenOptions
    {
        // When false, opening a project whose recorded engine_version differs from the running
        // engine fails without modifying the project file so the caller can obtain an explicit decision.
        bool AllowEngineVersionMismatch = false;
    };

    // Headless project lifecycle: create, open, and import folders with an active project and asset registry.
    class ProjectManager
    {
    public:
        ProjectManager() = default;

        // Inspects a project file's recorded engine_version against the running engine without opening it.
        [[nodiscard]] static bool InspectProjectVersion(
            const std::filesystem::path& projectFile,
            EngineVersionCheck& outCheck,
            std::string* error = nullptr);

        // Creates the .mofai file, metadata folder, and empty asset database in an existing empty
        // directory. Resource directories are not created automatically.
        [[nodiscard]] bool CreateProject(
            const std::filesystem::path& location,
            std::string_view projectName,
            std::string* error = nullptr);

        [[nodiscard]] bool CreateProject(
            const std::filesystem::path& location,
            std::string_view projectName,
            const ProjectCreationOptions& options,
            std::string* error = nullptr);

        // Loads a .mofai project, reconciles its asset registry with disk, and saves when changed.
        [[nodiscard]] bool OpenProject(
            const std::filesystem::path& projectFile,
            std::string* error = nullptr);

        [[nodiscard]] bool OpenProject(
            const std::filesystem::path& projectFile,
            const ProjectOpenOptions& options,
            std::string* error = nullptr);

        // Opens an existing .mofai in the folder, or turns the folder into a project without moving user files.
        // When projectName is empty, a valid name is derived from the folder name.
        [[nodiscard]] bool ImportFolder(
            const std::filesystem::path& folder,
            std::string_view projectName,
            std::string* error = nullptr);

        [[nodiscard]] bool ImportFolder(
            const std::filesystem::path& folder,
            std::string* error = nullptr);

        // Validates and persists updated settings for the active project without recreating its registry.
        [[nodiscard]] bool UpdateProjectSettings(
            const ProjectSettings& settings,
            std::string* error = nullptr);

        void CloseProject() noexcept { m_ActiveProject.reset(); }

        [[nodiscard]] bool HasActiveProject() const noexcept { return m_ActiveProject.has_value(); }
        [[nodiscard]] Project* GetActiveProject() noexcept
        {
            return m_ActiveProject ? &*m_ActiveProject : nullptr;
        }
        [[nodiscard]] const Project* GetActiveProject() const noexcept
        {
            return m_ActiveProject ? &*m_ActiveProject : nullptr;
        }

    private:
        std::optional<Project> m_ActiveProject;
    };
}
