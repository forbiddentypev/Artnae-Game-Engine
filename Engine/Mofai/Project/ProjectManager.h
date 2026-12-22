#pragma once

#include "Project.h"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace Mofai
{
    // Headless project lifecycle: create, open, and import folders with an active project and asset registry.
    class ProjectManager
    {
    public:
        ProjectManager() = default;

        // Creates the project structure, .mofai file, and empty asset database in an existing empty directory.
        [[nodiscard]] bool CreateProject(
            const std::filesystem::path& location,
            std::string_view projectName,
            std::string* error = nullptr);

        // Loads a .mofai project, reconciles its asset registry with disk, and saves when changed.
        [[nodiscard]] bool OpenProject(
            const std::filesystem::path& projectFile,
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
