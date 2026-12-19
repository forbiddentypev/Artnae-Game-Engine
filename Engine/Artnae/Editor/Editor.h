#pragma once

#include "AssetsBrowserPanel.h"
#include "AssetTreePanel.h"
#include "ArtnaeTheme.h"
#include "ConsolePanel.h"
#include "CodeEditorPanel.h"
#include "GamePanel.h"
#include "InspectorPanel.h"
#include "ProjectHub.h"
#include "ProjectSettingsPanel.h"
#include "SceneHierarchyPanel.h"
#include "ViewportPanel.h"
#include "ViewportRenderer.h"

#include <Project/Project.h>
#include <UI/UI.h>
#include <Scripting/Scripting.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <future>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Artnae::Editor
{
    // Editor tools borrow the Scene and UI layer. They do not own application or rendering systems.
    class Editor
    {
    public:
        Editor();

        void SetActiveScene(Scene* scene) noexcept;
        // Transient no-.art asset root mode for tests and tools.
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
        void ShowProjectHub(bool visible = true) noexcept;
        [[nodiscard]] bool IsProjectHubVisible() const noexcept;
        void SetNativeWindowHandle(void* handle) noexcept;
        [[nodiscard]] ProjectHub& GetProjectHub() noexcept { return m_ProjectHub; }
        [[nodiscard]] const ProjectHub& GetProjectHub() const noexcept { return m_ProjectHub; }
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
        [[nodiscard]] const std::vector<std::string>& GetConsoleMessages() const noexcept
        {
            return m_ConsoleMessages;
        }
        [[nodiscard]] CodeEditorPanel& GetCodeEditorPanel() noexcept { return m_CodeEditorPanel; }
        [[nodiscard]] const std::vector<Scripting::BuildDiagnostic>& GetBuildDiagnostics() const noexcept
        {
            return m_BuildDiagnostics;
        }
        [[nodiscard]] bool IsBuildInProgress() const noexcept { return m_BuildInProgress; }
        void TriggerProjectBuild();
        [[nodiscard]] bool SetPanelVisible(std::string_view panelName, bool visible) noexcept;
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
        void RenderDockspace();
        void PollBuildCompletion();
        void BuildDockLayout(bool reset);
        [[nodiscard]] std::pair<int, int> ToPixelSize(PanelSize size) const noexcept;
        void LogProjectWarnings(const Project& project);

        Scene* m_ActiveScene = nullptr;
        Entity m_Selection;
        std::filesystem::path m_LayoutFile;
        std::string m_LayoutFileUtf8;
        ProjectManager m_ProjectManager;
        AssetRegistry m_TransientRegistry;
        ProjectHub m_ProjectHub;
        std::vector<std::string> m_ConsoleMessages;
        std::vector<Scripting::BuildDiagnostic> m_BuildDiagnostics;
        std::future<Scripting::BuildResult> m_ActiveBuild;
        bool m_BuildInProgress = false;

        ViewportPanel m_ViewportPanel;
        GamePanel m_GamePanel;
        ViewportController m_ViewportController;
        ViewportRenderer m_ViewportRenderer;
        Renderer* m_ActiveRenderer = nullptr;
        SceneHierarchyPanel m_SceneHierarchyPanel;
        AssetTreePanel m_AssetTreePanel;
        InspectorPanel m_InspectorPanel;
        AssetsBrowserPanel m_AssetsBrowserPanel;
        ConsolePanel m_ConsolePanel;
        ProjectSettingsPanel m_ProjectSettingsPanel;
        CodeEditorPanel m_CodeEditorPanel;
        std::array<EditorPanel*, 9> m_Panels;
        PanelSize m_ViewportContentSize;
        PanelSize m_GameContentSize;
        float m_FramebufferScaleX = 1.0f;
        float m_FramebufferScaleY = 1.0f;
        bool m_ResetLayoutRequested = false;
    };
}
