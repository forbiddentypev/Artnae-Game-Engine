#pragma once

#include "AssetsBrowserPanel.h"
#include "AudioMixerPanel.h"
#include "AssetTreePanel.h"
#include "MofaiTheme.h"
#include "ConsolePanel.h"
#include "CodeEditorPanel.h"
#include "GamePanel.h"
#include "InspectorPanel.h"
#include "ObjectCreationWindow.h"
#include "ParticlePreviewPanel.h"
#include "NavigationPanel.h"
#include "TerrainPanel.h"
#include "PrimitiveAssets.h"
#include "ProjectHub.h"
#include "ProjectSettingsPanel.h"
#include "SceneHierarchyPanel.h"
#include "ViewportPanel.h"
#include "ViewportRenderer.h"

#include <Project/Project.h>
#include <Runtime/SceneRuntime.h>
#include <UI/UI.h>
#include <Scripting/Scripting.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <future>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Mofai::Editor
{
    enum class PlayState { Editing, Playing, Paused };

    // Editor tools borrow the Scene and UI layer. They do not own application or rendering systems.
    class Editor
    {
    public:
        Editor();
        ~Editor();

        void SetActiveScene(Scene* scene) noexcept;
        [[nodiscard]] PlayState GetPlayState() const noexcept { return m_PlayState; }
        [[nodiscard]] Scene* GetActiveScene() noexcept { return m_ActiveScene; }
        [[nodiscard]] bool StartPlay(std::string* error = nullptr);
        void PausePlay();
        void StopPlay() noexcept;
        void TickPlay(float seconds);
        void DrawPlayScene(int width, int height);
        [[nodiscard]] bool OpenScene(const std::filesystem::path& file, std::string* error = nullptr);
        [[nodiscard]] bool SaveScene(std::string* error = nullptr);
        // Transient no-.mofai asset root mode for tests and tools.
        [[nodiscard]] bool SetProjectRoot(const std::filesystem::path& root, std::string* error = nullptr);
        [[nodiscard]] bool CreateProject(
            const std::filesystem::path& location,
            std::string_view projectName,
            std::string* error = nullptr);
        [[nodiscard]] bool OpenProject(
            const std::filesystem::path& projectFile,
            std::string* error = nullptr);
        [[nodiscard]] bool ImportFolder(
            const std::filesystem::path& folder,
            std::string_view projectName = {},
            std::string* error = nullptr);
        void CloseProject();
        // Creates the Project Hub on demand when visible; hiding keeps the instance alive.
        void ShowProjectHub(bool visible = true) noexcept;
        [[nodiscard]] bool IsProjectHubVisible() const noexcept;
        void SetNativeWindowHandle(void* handle) noexcept;
        [[nodiscard]] ProjectHub* GetProjectHub() noexcept { return m_ProjectHub.get(); }
        [[nodiscard]] const ProjectHub* GetProjectHub() const noexcept { return m_ProjectHub.get(); }
        [[nodiscard]] ProjectHub& GetOrCreateProjectHub();
        // Destroys the Project Hub once a Create/Open/Import operation has completed successfully.
        void PollProjectHubLifecycle() noexcept;
        [[nodiscard]] bool HasActiveProject() const noexcept;
        [[nodiscard]] bool IsTransientProjectRoot() const noexcept;
        [[nodiscard]] Project* GetActiveProject() noexcept;
        [[nodiscard]] const Project* GetActiveProject() const noexcept;
        [[nodiscard]] AssetRegistry* GetAssetRegistry() noexcept;
        [[nodiscard]] const AssetRegistry* GetAssetRegistry() const noexcept;
        [[nodiscard]] std::filesystem::path GetProjectRoot() const;
        [[nodiscard]] bool SetLayoutFile(const std::filesystem::path& path, std::string* error = nullptr);
        [[nodiscard]] static std::filesystem::path GetDefaultLayoutFilePath();
        void AddConsoleMessage(std::string message);
        void PrepareFrame(const UI::ImGuiLayer& ui);
        void Render(
            const UI::ImGuiLayer& ui,
            RenderTargetView viewportImage = {},
            RenderTargetView gameImage = {},
            float deltaSeconds = 0.0f);
        [[nodiscard]] bool InitializeViewportRenderer(Renderer& renderer, std::string* error = nullptr);
        [[nodiscard]] bool InitializeViewportRenderer(
            Renderer& renderer,
            const ViewportEnvironmentSettings& settings,
            std::string* error = nullptr);
        void ShutdownViewportRenderer(Renderer& renderer) noexcept;
        [[nodiscard]] bool IsViewportRendererInitialized() const noexcept
        {
            return m_ViewportRenderer.IsInitialized();
        }
        [[nodiscard]] bool RenderViewport(
            Renderer& renderer,
            RenderTargetHandle target,
            std::string* error = nullptr);

        [[nodiscard]] Entity GetSelection() const noexcept { return m_Selection; }
        // An empty entity clears selection. Invalid entities leave it unchanged.
        [[nodiscard]] bool SetSelection(Entity entity) noexcept;
        // Creates a primitive-backed entity in Edit Mode, generating and registering project assets on demand.
        [[nodiscard]] bool CreatePrimitive(PrimitiveType type, std::string* error = nullptr);
        // Creates a scene object or hierarchy for every mesh in a registered model asset and selects the root.
        [[nodiscard]] bool SpawnModel(const AssetId& modelAsset, std::string* error = nullptr);
        // Creates an empty scene entity in Edit Mode without requiring a project or model assets.
        [[nodiscard]] bool CreateEmptyEntity(std::string* error = nullptr);
        // Drops the editor preview runtime so material/asset edits are reflected in the viewport.
        void NotifyMaterialChanged() noexcept;
        void ShowObjectCreationWindow() noexcept { m_ObjectCreationWindow.Open(); }
        void HideObjectCreationWindow() noexcept { m_ObjectCreationWindow.Close(); }
        [[nodiscard]] bool IsObjectCreationWindowOpen() const noexcept
        {
            return m_ObjectCreationWindow.IsOpen();
        }
        [[nodiscard]] ObjectCreationWindow& GetObjectCreationWindow() noexcept
        {
            return m_ObjectCreationWindow;
        }
        [[nodiscard]] const ObjectCreationWindow& GetObjectCreationWindow() const noexcept
        {
            return m_ObjectCreationWindow;
        }
        [[nodiscard]] const std::vector<std::string>& GetConsoleMessages() const noexcept
        {
            return m_ConsoleMessages;
        }
        // C++ Editor is created on demand; GetCodeEditorPanel returns null until then.
        [[nodiscard]] CodeEditorPanel& GetOrCreateCodeEditorPanel();
        [[nodiscard]] CodeEditorPanel* GetCodeEditorPanel() noexcept { return m_CodeEditorPanel.get(); }
        [[nodiscard]] const CodeEditorPanel* GetCodeEditorPanel() const noexcept
        {
            return m_CodeEditorPanel.get();
        }
        [[nodiscard]] bool OpenSourceFile(
            const std::filesystem::path& path,
            std::string* error = nullptr);
        [[nodiscard]] bool OpenSourceAtLocation(
            const std::filesystem::path& path,
            int line,
            int column = 1,
            std::string* error = nullptr);
        // Destroys the C++ Editor instance once it is closed with no open documents.
        void PollEditorPanelLifecycle() noexcept;
        // Game Panel is created only when a project build is invoked.
        [[nodiscard]] GamePanel* GetGamePanel() noexcept { return m_GamePanel.get(); }
        [[nodiscard]] const GamePanel* GetGamePanel() const noexcept { return m_GamePanel.get(); }
        [[nodiscard]] bool HasGamePanel() const noexcept { return m_GamePanel != nullptr; }
        [[nodiscard]] const std::vector<Scripting::BuildDiagnostic>& GetBuildDiagnostics() const noexcept
        {
            return m_BuildDiagnostics;
        }
        [[nodiscard]] bool IsBuildInProgress() const noexcept { return m_BuildInProgress; }
        void TriggerProjectBuild();
        [[nodiscard]] bool SetPanelVisible(std::string_view panelName, bool visible) noexcept;
        [[nodiscard]] bool IsPanelVisible(std::string_view panelName) const noexcept;
        void ResetLayout() noexcept;
        [[nodiscard]] std::pair<int, int> GetViewportRenderSize() const noexcept;
        [[nodiscard]] std::pair<int, int> GetGameRenderSize() const noexcept;
        [[nodiscard]] ViewportController& GetViewportController() noexcept { return m_ViewportController; }
        [[nodiscard]] const ViewportController& GetViewportController() const noexcept { return m_ViewportController; }
        [[nodiscard]] ViewportPanel& GetViewportPanel() noexcept { return m_ViewportPanel; }
        [[nodiscard]] const ViewportPanel& GetViewportPanel() const noexcept { return m_ViewportPanel; }
        [[nodiscard]] const EditorCamera& GetViewportCamera() const noexcept
        {
            return m_ViewportController.GetCamera();
        }
        [[nodiscard]] const Math::Matrix4& GetViewportViewMatrix() const noexcept
        {
            return m_ViewportController.GetCamera().GetViewMatrix();
        }
        [[nodiscard]] const Math::Matrix4& GetViewportProjectionMatrix() const noexcept
        {
            return m_ViewportController.GetCamera().GetProjectionMatrix();
        }
        [[nodiscard]] bool IsViewportInteracting() const noexcept
        {
            return m_ViewportController.IsInteracting();
        }
        [[nodiscard]] bool WasViewportEscapeConsumed() const noexcept
        {
            return m_ViewportController.WasEscapeConsumed();
        }

    private:
        void LoadProjectScene();
        void RenderDockspace();
        void PollBuildCompletion();
        void BuildDockLayout(bool reset);
        GamePanel& EnsureGamePanel();
        [[nodiscard]] EditorPanel* FindPanel(std::string_view panelName) noexcept;
        [[nodiscard]] const EditorPanel* FindPanel(std::string_view panelName) const noexcept;
        void MarkProjectHubCloseRequested() noexcept;
        [[nodiscard]] std::pair<int, int> ToPixelSize(PanelSize size) const noexcept;
        void LogProjectWarnings(const Project& project);

        Scene* m_ActiveScene = nullptr;
        Scene* m_EditScene = nullptr;
        std::unique_ptr<Scene> m_PlayScene;
        std::unique_ptr<SceneRuntime> m_PlayRuntime;
        std::unique_ptr<SceneRuntime> m_EditRuntime;
        float m_PreviewRetry = 0;
        bool m_PreviewErrorReported = false;
        PlayState m_PlayState = PlayState::Editing;
        Entity m_EditSelection;
        float m_PlayAccumulator = 0;
        std::filesystem::path m_SceneFile;
        Entity m_Selection;
        std::filesystem::path m_LayoutFile;
        std::string m_LayoutFileUtf8;
        ProjectManager m_ProjectManager;
        AssetRegistry m_TransientRegistry;
        std::unique_ptr<ProjectHub> m_ProjectHub;
        bool m_ProjectHubCloseRequested = false;
        void* m_NativeWindowHandle = nullptr;
        std::vector<std::string> m_ConsoleMessages;
        std::vector<Scripting::BuildDiagnostic> m_BuildDiagnostics;
        std::future<Scripting::BuildResult> m_ActiveBuild;
        bool m_BuildInProgress = false;

        ViewportPanel m_ViewportPanel;
        std::unique_ptr<GamePanel> m_GamePanel;
        ViewportController m_ViewportController;
        ViewportRenderer m_ViewportRenderer;
        Renderer* m_ActiveRenderer = nullptr;
        SceneHierarchyPanel m_SceneHierarchyPanel;
        ObjectCreationWindow m_ObjectCreationWindow;
        AssetTreePanel m_AssetTreePanel;
        InspectorPanel m_InspectorPanel;
        AssetsBrowserPanel m_AssetsBrowserPanel;
        ConsolePanel m_ConsolePanel;
        ProjectSettingsPanel m_ProjectSettingsPanel;
        AudioMixerPanel m_AudioMixerPanel;
        ParticlePreviewPanel m_ParticlePreviewPanel;
        NavigationPanel m_NavigationPanel;
        TerrainPanel m_TerrainPanel;
        std::unique_ptr<CodeEditorPanel> m_CodeEditorPanel;
        unsigned int m_CodeEditorDockId = 0;
        unsigned int m_GameDockId = 0;
        std::array<EditorPanel*, 11> m_Panels;
        PanelSize m_ViewportContentSize;
        PanelSize m_GameContentSize;
        float m_FramebufferScaleX = 1.0f;
        float m_FramebufferScaleY = 1.0f;
        bool m_ResetLayoutRequested = false;
    };
}
