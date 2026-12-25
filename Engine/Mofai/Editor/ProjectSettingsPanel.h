#pragma once

#include "EditorPanel.h"

#include <Project/ProjectSettings.h>

#include <memory>
#include <string>

namespace Mofai::Editor
{
    class ProjectSettingsPanel final : public EditorPanel
    {
    public:
        ProjectSettingsPanel() : EditorPanel("Project Settings") {}
        void Render(PanelContext& context) override;

    private:
        struct FileDialogState;

        void SyncBuffers(const ProjectSettings& settings);
        void CopyToBuffer(char* buffer, std::size_t size, const std::filesystem::path& value);
        void RequestCMakeRootDialog(Editor* owner);
        void PollCMakeRootDialog();

        std::string m_LoadedProjectFile;
        ProjectSettings m_LoadedSettings;
        char m_MaterialsDirectory[256]{};
        char m_ShadersDirectory[256]{};
        char m_TexturesDirectory[256]{};
        char m_ModelsDirectory[256]{};
        char m_ScenesDirectory[256]{};
        char m_ScriptsDirectory[256]{};
        char m_TerrainDirectory[256]{};
        char m_BuildDirectory[256]{};
        char m_CMakeRoot[512]{};
        char m_BuildConfiguration[128]{};
        std::shared_ptr<FileDialogState> m_CMakeRootDialog;
        std::string m_SettingsError;
    };
}
