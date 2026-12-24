#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace Mofai::Editor
{
    // Testable, project-relative folder browser used by editor dialogs. Never exposes paths
    // outside the project root and lets users navigate existing folders and create new ones.
    class ProjectFolderBrowser
    {
    public:
        [[nodiscard]] bool SetRootAndFolder(
            const std::filesystem::path& projectRoot,
            const std::filesystem::path& initialRelativeFolder = {},
            std::string* error = nullptr);

        [[nodiscard]] const std::filesystem::path& GetProjectRoot() const noexcept { return m_ProjectRoot; }
        [[nodiscard]] const std::filesystem::path& GetCurrentFolder() const noexcept { return m_CurrentFolder; }
        [[nodiscard]] const std::vector<std::filesystem::path>& GetChildFolders() const noexcept { return m_ChildFolders; }
        // Cumulative project-relative folders from the project root to the current folder.
        [[nodiscard]] const std::vector<std::filesystem::path>& GetBreadcrumbs() const noexcept { return m_Breadcrumbs; }

        [[nodiscard]] bool SetCurrentFolder(
            const std::filesystem::path& relativeFolder,
            std::string* error = nullptr);
        [[nodiscard]] bool NavigateUp(std::string* error = nullptr);
        [[nodiscard]] bool NavigateInto(
            const std::filesystem::path& childName,
            std::string* error = nullptr);
        [[nodiscard]] bool CreateFolder(
            std::string_view name,
            std::string* error = nullptr);

        [[nodiscard]] std::filesystem::path GetAbsoluteCurrentFolder() const;

    private:
        void Refresh();

        std::filesystem::path m_ProjectRoot;
        std::filesystem::path m_CurrentFolder;
        std::vector<std::filesystem::path> m_ChildFolders;
        std::vector<std::filesystem::path> m_Breadcrumbs;
    };

    // Normalizes a project-relative or project-contained absolute folder path.
    // The project root itself is represented by an empty relative path.
    [[nodiscard]] bool NormalizeProjectRelativeFolder(
        const std::filesystem::path& projectRoot,
        const std::filesystem::path& folder,
        std::filesystem::path& outRelative,
        std::string* error = nullptr);
}
