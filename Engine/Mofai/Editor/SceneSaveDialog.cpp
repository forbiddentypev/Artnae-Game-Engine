#include "SceneSaveDialog.h"

#include <Assets/Asset.h>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <system_error>

namespace Mofai::Editor
{
    namespace
    {
        bool EqualsIgnoreCase(std::string_view left, std::string_view right)
        {
            if (left.size() != right.size())
                return false;
            for (std::size_t index = 0; index < left.size(); ++index)
            {
                if (std::tolower(static_cast<unsigned char>(left[index])) !=
                    std::tolower(static_cast<unsigned char>(right[index])))
                    return false;
            }
            return true;
        }

        std::string Trim(std::string_view value)
        {
            const auto first = value.find_first_not_of(" \t\r\n");
            if (first == std::string_view::npos)
                return {};
            const auto last = value.find_last_not_of(" \t\r\n");
            return std::string{value.substr(first, last - first + 1)};
        }
    }

    bool NormalizeSceneDestination(
        const std::filesystem::path& projectRoot,
        const std::filesystem::path& destination,
        std::filesystem::path& outRelative,
        std::string* error)
    {
        if (error)
            error->clear();
        outRelative.clear();
        if (projectRoot.empty())
        {
            if (error)
                *error = "A project root is required to save scenes.";
            return false;
        }
        if (destination.empty())
        {
            if (error)
                *error = "Enter a scene file name.";
            return false;
        }
        std::filesystem::path relative = destination;
        if (relative.is_absolute())
        {
            std::error_code filesystemError;
            const auto canonicalRoot = std::filesystem::weakly_canonical(projectRoot, filesystemError);
            if (filesystemError)
            {
                if (error)
                    *error = "Could not resolve project root: " + filesystemError.message();
                return false;
            }
            const auto canonicalDestination = std::filesystem::weakly_canonical(relative, filesystemError);
            if (filesystemError)
            {
                if (error)
                    *error = "Could not resolve scene destination: " + filesystemError.message();
                return false;
            }
            relative = canonicalDestination.lexically_relative(canonicalRoot);
            if (relative.empty() || relative.is_absolute() || relative.generic_string().starts_with(".."))
            {
                if (error)
                    *error = "Scene destination must stay inside the project root.";
                return false;
            }
        }
        relative = relative.lexically_normal();
        for (const auto& component : relative)
        {
            if (component == "..")
            {
                if (error)
                    *error = "Scene destination cannot contain parent traversal.";
                return false;
            }
            if (component == "/" || component == "\\")
            {
                if (error)
                    *error = "Scene destination must be project-relative.";
                return false;
            }
        }
        if (relative.empty() || relative == ".")
        {
            if (error)
                *error = "Enter a scene file name.";
            return false;
        }
        std::string extension = relative.extension().string();
        if (extension.empty())
            relative += ".scene";
        else if (!EqualsIgnoreCase(extension, ".scene"))
        {
            if (error)
                *error = "Scene files must use the .scene extension.";
            return false;
        }
        std::string pathError;
        if (!ValidateAssetRelativePath(relative, &pathError))
        {
            if (error)
                *error = "Invalid scene destination: " + pathError;
            return false;
        }
        outRelative = relative.lexically_normal();
        return true;
    }

    bool SceneSaveDialog::Open(
        const std::filesystem::path& projectRoot,
        const std::filesystem::path& initialFolder,
        std::string_view initialFilename,
        std::string* error)
    {
        Close();
        if (error)
            error->clear();
        if (!m_Browser.SetRootAndFolder(projectRoot, initialFolder, error))
            return false;
        SetFilename(initialFilename);
        m_Open = true;
        return true;
    }

    void SceneSaveDialog::Close() noexcept
    {
        m_Open = false;
        m_Browser = {};
        m_Filename.clear();
        m_FilenameBuffer[0] = '\0';
        m_SetAsPrimary = false;
    }

    void SceneSaveDialog::SetFilename(std::string_view filename) noexcept
    {
        m_Filename = Trim(filename);
        const std::size_t length = std::min(m_Filename.size(), sizeof(m_FilenameBuffer) - 1);
        std::memcpy(m_FilenameBuffer, m_Filename.data(), length);
        m_FilenameBuffer[length] = '\0';
    }

    bool SceneSaveDialog::BuildDestination(
        std::filesystem::path& outRelative,
        std::string* error) const
    {
        if (error)
            error->clear();
        outRelative.clear();
        if (!m_Open || m_Browser.GetProjectRoot().empty())
        {
            if (error)
                *error = "The scene save dialog is not open.";
            return false;
        }
        // The UI edits the buffer directly; keep m_Filename in sync through a copy.
        const std::string filename = Trim(m_FilenameBuffer);
        if (filename.empty())
        {
            if (error)
                *error = "Enter a scene file name.";
            return false;
        }
        if (filename.find('/') != std::string::npos || filename.find('\\') != std::string::npos ||
            filename == "." || filename == "..")
        {
            if (error)
                *error = "Scene file name cannot contain path separators.";
            return false;
        }
        std::filesystem::path candidate = m_Browser.GetCurrentFolder() / filename;
        return NormalizeSceneDestination(m_Browser.GetProjectRoot(), candidate, outRelative, error);
    }
}
