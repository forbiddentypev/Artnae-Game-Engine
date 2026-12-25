#pragma once

#include "ProjectFolderBrowser.h"

#include <filesystem>
#include <string>
#include <string_view>

namespace Mofai::Editor
{
    // Normalizes a scene destination inside the project. Relative paths are project-relative;
    // absolute paths must stay inside the project root. A missing .scene extension is appended.
    [[nodiscard]] bool NormalizeSceneDestination(
        const std::filesystem::path& projectRoot,
        const std::filesystem::path& destination,
        std::filesystem::path& outRelative,
        std::string* error = nullptr);

    // State for the Scene > Save Scene As dialog. UI rendering lives in Editor; this class is
    // headless-testable navigation, folder creation, and destination validation.
    class SceneSaveDialog
    {
    public:
        [[nodiscard]] bool Open(
            const std::filesystem::path& projectRoot,
            const std::filesystem::path& initialFolder = {},
            std::string_view initialFilename = {},
            std::string* error = nullptr);
        void Close() noexcept;
        [[nodiscard]] bool IsOpen() const noexcept { return m_Open; }

        [[nodiscard]] ProjectFolderBrowser& GetBrowser() noexcept { return m_Browser; }
        [[nodiscard]] const ProjectFolderBrowser& GetBrowser() const noexcept { return m_Browser; }

        void SetFilename(std::string_view filename) noexcept;
        [[nodiscard]] const std::string& GetFilename() const noexcept { return m_Filename; }
        [[nodiscard]] char* GetFilenameBuffer() noexcept { return m_FilenameBuffer; }
        [[nodiscard]] std::size_t GetFilenameBufferSize() const noexcept { return sizeof(m_FilenameBuffer); }

        // "Set as Primary Scene" checkbox state. Closed/opened dialogs default to false.
        void SetSetAsPrimary(bool setAsPrimary) noexcept { m_SetAsPrimary = setAsPrimary; }
        [[nodiscard]] bool GetSetAsPrimary() const noexcept { return m_SetAsPrimary; }

        [[nodiscard]] bool BuildDestination(
            std::filesystem::path& outRelative,
            std::string* error = nullptr) const;

    private:
        ProjectFolderBrowser m_Browser;
        std::string m_Filename;
        char m_FilenameBuffer[256]{};
        bool m_SetAsPrimary = false;
        bool m_Open = false;
    };
}
