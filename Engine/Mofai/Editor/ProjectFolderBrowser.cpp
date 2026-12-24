#include "ProjectFolderBrowser.h"

#include <algorithm>
#include <cctype>
#include <system_error>

namespace Mofai::Editor
{
    namespace
    {
        std::string Trim(std::string_view value)
        {
            const auto first = value.find_first_not_of(" \t\r\n");
            if (first == std::string_view::npos)
                return {};
            const auto last = value.find_last_not_of(" \t\r\n");
            return std::string{value.substr(first, last - first + 1)};
        }

        bool IsIgnoredMetadataFolder(std::string_view name)
        {
            if (name.empty() || name.front() == '.')
                return true;
            return name == "mofai" || name == "artnae";
        }
    }

    bool NormalizeProjectRelativeFolder(
        const std::filesystem::path& projectRoot,
        const std::filesystem::path& folder,
        std::filesystem::path& outRelative,
        std::string* error)
    {
        if (error)
            error->clear();
        outRelative.clear();
        std::filesystem::path relative = folder;
        if (relative.is_absolute())
        {
            if (projectRoot.empty())
            {
                if (error)
                    *error = "Project root is required for an absolute folder path.";
                return false;
            }
            std::error_code filesystemError;
            const auto canonicalRoot = std::filesystem::weakly_canonical(projectRoot, filesystemError);
            if (filesystemError)
            {
                if (error)
                    *error = "Could not resolve project root: " + filesystemError.message();
                return false;
            }
            const auto canonicalFolder = std::filesystem::weakly_canonical(relative, filesystemError);
            if (filesystemError)
            {
                if (error)
                    *error = "Could not resolve folder path: " + filesystemError.message();
                return false;
            }
            relative = canonicalFolder.lexically_relative(canonicalRoot);
            if (relative.empty() || relative.is_absolute() || relative.generic_string().starts_with(".."))
            {
                if (error)
                    *error = "Folder must stay inside the project root: " + folder.string();
                return false;
            }
        }
        if (relative.empty())
            return true;
        for (const auto& component : relative)
        {
            if (component == "..")
            {
                if (error)
                    *error = "Folder cannot contain parent traversal: " + folder.generic_string();
                return false;
            }
            if (component == "/" || component == "\\")
            {
                if (error)
                    *error = "Folder must be relative to the project root: " + folder.generic_string();
                return false;
            }
        }
        relative = relative.lexically_normal();
        const std::string text = relative.generic_string();
        if (text == ".")
            return true;
        if (text.empty() || relative.is_absolute())
        {
            if (error)
                *error = "Folder must be inside the project root: " + folder.generic_string();
            return false;
        }
        if (text.find_first_of("\r\n\0", 0, 3) != std::string::npos)
        {
            if (error)
                *error = "Folder cannot contain line breaks or null characters.";
            return false;
        }
        outRelative = relative;
        return true;
    }

    bool ProjectFolderBrowser::SetRootAndFolder(
        const std::filesystem::path& projectRoot,
        const std::filesystem::path& initialRelativeFolder,
        std::string* error)
    {
        if (error)
            error->clear();
        if (projectRoot.empty())
        {
            if (error)
                *error = "Project root cannot be empty.";
            return false;
        }
        std::error_code filesystemError;
        const auto canonicalRoot = std::filesystem::canonical(projectRoot, filesystemError);
        if (filesystemError || !std::filesystem::is_directory(canonicalRoot, filesystemError) || filesystemError)
        {
            if (error)
                *error = "Project root is not an accessible directory: " + projectRoot.string();
            return false;
        }
        m_ProjectRoot = canonicalRoot;
        m_CurrentFolder.clear();
        std::filesystem::path requested;
        if (!NormalizeProjectRelativeFolder(m_ProjectRoot, initialRelativeFolder, requested, error))
            return false;
        // Fall back to the deepest existing ancestor when the suggested folder was removed.
        while (!requested.empty())
        {
            if (std::filesystem::is_directory(m_ProjectRoot / requested, filesystemError) && !filesystemError)
                break;
            requested = requested.parent_path();
        }
        m_CurrentFolder = requested.lexically_normal();
        if (m_CurrentFolder == ".")
            m_CurrentFolder.clear();
        Refresh();
        return true;
    }

    std::filesystem::path ProjectFolderBrowser::GetAbsoluteCurrentFolder() const
    {
        return m_ProjectRoot / m_CurrentFolder;
    }

    void ProjectFolderBrowser::Refresh()
    {
        m_ChildFolders.clear();
        m_Breadcrumbs.clear();
        if (m_ProjectRoot.empty())
            return;
        std::filesystem::path accumulated;
        for (const auto& component : m_CurrentFolder)
        {
            accumulated /= component;
            m_Breadcrumbs.push_back(accumulated);
        }

        std::error_code error;
        const std::filesystem::path absolute = GetAbsoluteCurrentFolder();
        std::filesystem::directory_iterator iterator(absolute, error);
        if (error)
            return;
        for (; iterator != std::filesystem::directory_iterator(); iterator.increment(error))
        {
            if (error)
                break;
            const auto status = iterator->symlink_status(error);
            if (error)
                break;
            if (std::filesystem::is_symlink(status) || !std::filesystem::is_directory(status))
                continue;
            const std::string name = iterator->path().filename().string();
            if (IsIgnoredMetadataFolder(name))
                continue;
            m_ChildFolders.push_back(iterator->path().filename());
        }
        std::sort(m_ChildFolders.begin(), m_ChildFolders.end(), [](const auto& left, const auto& right) {
            return left.generic_string() < right.generic_string();
        });
    }

    bool ProjectFolderBrowser::SetCurrentFolder(
        const std::filesystem::path& relativeFolder,
        std::string* error)
    {
        if (error)
            error->clear();
        if (m_ProjectRoot.empty())
        {
            if (error)
                *error = "Project folder browser has no root.";
            return false;
        }
        std::filesystem::path normalized;
        if (!NormalizeProjectRelativeFolder(m_ProjectRoot, relativeFolder, normalized, error))
            return false;
        std::error_code filesystemError;
        if (!std::filesystem::is_directory(m_ProjectRoot / normalized, filesystemError) || filesystemError)
        {
            if (error)
                *error = "Folder does not exist inside the project: " + normalized.generic_string();
            return false;
        }
        m_CurrentFolder = normalized;
        Refresh();
        return true;
    }

    bool ProjectFolderBrowser::NavigateUp(std::string* error)
    {
        if (m_CurrentFolder.empty())
        {
            if (error)
                error->clear();
            return false;
        }
        return SetCurrentFolder(m_CurrentFolder.parent_path(), error);
    }

    bool ProjectFolderBrowser::NavigateInto(
        const std::filesystem::path& childName,
        std::string* error)
    {
        if (childName.empty() || childName.is_absolute() ||
            childName == "." || childName == ".." ||
            childName.generic_string().find('/') != std::string::npos ||
            childName.generic_string().find('\\') != std::string::npos)
        {
            if (error)
                *error = "Folder name must be a single directory name.";
            return false;
        }
        std::filesystem::path next = m_CurrentFolder / childName;
        return SetCurrentFolder(next.lexically_normal(), error);
    }

    bool ProjectFolderBrowser::CreateFolder(
        std::string_view name,
        std::string* error)
    {
        if (error)
            error->clear();
        if (m_ProjectRoot.empty())
        {
            if (error)
                *error = "Project folder browser has no root.";
            return false;
        }
        const std::string trimmed = Trim(name);
        if (trimmed.empty() || trimmed == "." || trimmed == ".." ||
            trimmed.find('/') != std::string::npos ||
            trimmed.find('\\') != std::string::npos ||
            trimmed.find_first_of("\r\n\0", 0, 3) != std::string::npos)
        {
            if (error)
                *error = "Enter a single folder name without path separators.";
            return false;
        }
        const std::filesystem::path target = GetAbsoluteCurrentFolder() / trimmed;
        std::error_code filesystemError;
        if (std::filesystem::exists(target, filesystemError))
        {
            if (filesystemError || !std::filesystem::is_directory(target, filesystemError) || filesystemError)
            {
                if (error)
                    *error = "A file already exists with that name.";
                return false;
            }
            Refresh();
            return true;
        }
        if (!std::filesystem::create_directory(target, filesystemError) || filesystemError)
        {
            if (error)
                *error = "Could not create folder '" + trimmed + "': " + filesystemError.message();
            return false;
        }
        Refresh();
        return true;
    }
}
