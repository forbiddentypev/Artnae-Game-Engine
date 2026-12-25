#pragma once

#include <Project/ProjectManager.h>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

namespace Mofai::Editor
{
    class Editor;

    enum class ProjectHubTab
    {
        Create,
        Open,
        Import
    };

    // Project Hub window and dialog result marshaling. ImGui is only touched from Render on the main thread.
    class ProjectHub
    {
    public:
        ProjectHub();
        ~ProjectHub();

        ProjectHub(const ProjectHub&) = delete;
        ProjectHub& operator=(const ProjectHub&) = delete;

        void SetVisible(bool visible) noexcept { m_Visible = visible; }
        [[nodiscard]] bool IsVisible() const noexcept { return m_Visible; }
        void SetActiveTab(ProjectHubTab tab) noexcept;
        [[nodiscard]] ProjectHubTab GetActiveTab() const noexcept { return m_ActiveTab; }
        void ShowCreateTab() noexcept { SetActiveTab(ProjectHubTab::Create); }
        void ShowOpenTab() noexcept { SetActiveTab(ProjectHubTab::Open); }
        void ShowImportTab() noexcept { SetActiveTab(ProjectHubTab::Import); }

        // Opaque SDL_Window handle used for native dialogs; null falls back to text fields.
        void SetNativeWindowHandle(void* handle) noexcept { m_NativeWindowHandle = handle; }
        [[nodiscard]] bool IsNativeDialogPending() const noexcept { return m_PendingDialog != nullptr; }

        void SetCreateName(std::string_view name);
        void SetCreateLocation(const std::filesystem::path& location);
        // Optional resource directory configuration and C++ CMake template generation.
        void SetCreateOptions(const ProjectCreationOptions& options);
        [[nodiscard]] ProjectCreationOptions GetCreateOptions() const;
        void SetCreateGenerateCppProject(bool generate) noexcept { m_CreateGenerateCpp = generate; }
        void SetCreateCMakeRoot(const std::filesystem::path& cmakeRoot);
        [[nodiscard]] std::filesystem::path GetCreateCMakeRoot() const;
        void SetCreateBuildConfiguration(std::string_view configuration);
        [[nodiscard]] std::string GetCreateBuildConfiguration() const;
        void SetOpenProjectPath(const std::filesystem::path& projectPath);
        void SetOpenCMakeRoot(const std::filesystem::path& cmakeRoot);
        [[nodiscard]] std::filesystem::path GetOpenCMakeRoot() const;
        void SetImportFolder(const std::filesystem::path& folder);
        void SetImportName(std::string_view name);
        void SetImportCMakeRoot(const std::filesystem::path& cmakeRoot);
        [[nodiscard]] std::filesystem::path GetImportCMakeRoot() const;

        [[nodiscard]] const std::string& GetCreateError() const noexcept { return m_CreateError; }
        [[nodiscard]] const std::string& GetOpenError() const noexcept { return m_OpenError; }
        [[nodiscard]] const std::string& GetImportError() const noexcept { return m_ImportError; }

        bool SubmitCreate(Editor& editor, std::string* error = nullptr);
        bool SubmitOpen(Editor& editor, std::string* error = nullptr);
        bool SubmitImport(Editor& editor, std::string* error = nullptr);

        // Applies any completed native dialog result on the main thread; safe to call without ImGui.
        void PollNativeDialog();
        // Draws the hub window. Requires an active ImGui context.
        void Render(Editor& editor);

    private:
        enum class DialogKind
        {
            CreateLocation,
            OpenProjectFile,
            ImportFolder,
            CreateCMakeRoot,
            OpenCMakeRoot,
            ImportCMakeRoot
        };

        struct DialogState;

        void RequestFolderDialog(DialogKind kind, const char* defaultLocation);
        void RequestFileDialog(DialogKind kind, const char* defaultLocation, bool cmakeRootSelection = false);
        void ApplyDialogResult(
            DialogKind kind,
            bool cancelled,
            const std::string& path,
            const std::string& error);
        [[nodiscard]] bool CanUseNativeDialogs() const noexcept;

        void RenderCreateTab(Editor& editor);
        void RenderOpenTab(Editor& editor);
        void RenderImportTab(Editor& editor);

        char m_CreateName[128]{};
        char m_CreateLocation[512]{};
        char m_CreateMaterials[256]{};
        char m_CreateShaders[256]{};
        char m_CreateTextures[256]{};
        char m_CreateModels[256]{};
        char m_CreateScenes[256]{};
        char m_CreateScripts[256]{};
        char m_CreateTerrain[256]{};
        char m_CreateBuild[256]{};
        char m_CreateCMakeRoot[512]{};
        char m_CreateBuildConfiguration[128]{};
        bool m_CreateGenerateCpp = false;
        char m_OpenProjectFile[512]{};
        char m_OpenCMakeRoot[512]{};
        char m_ImportFolder[512]{};
        char m_ImportName[128]{};
        char m_ImportCMakeRoot[512]{};
        std::string m_CreateError;
        std::string m_OpenError;
        std::string m_ImportError;

        ProjectHubTab m_ActiveTab = ProjectHubTab::Create;
        bool m_RequestTabSelection = false;
        bool m_Visible = false;
        void* m_NativeWindowHandle = nullptr;
        std::shared_ptr<DialogState> m_PendingDialog;
    };
}
