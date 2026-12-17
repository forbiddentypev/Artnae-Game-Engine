#pragma once

#include "AssetsBrowserPanel.h"
#include "AssetTreePanel.h"
#include "ArtnaeTheme.h"
#include "ConsolePanel.h"
#include "CodeEditorPanel.h"
#include "GamePanel.h"
#include "InspectorPanel.h"
#include "ProjectSettingsPanel.h"
#include "SceneHierarchyPanel.h"
#include "ViewportPanel.h"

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
        [[nodiscard]] bool SetProjectRoot(const std::filesystem::path& root, std::string* error = nullptr);
        [[nodiscard]] bool SetLayoutFile(const std::filesystem::path& path, std::string* error = nullptr);
        [[nodiscard]] static std::filesystem::path GetDefaultLayoutFilePath();
        void AddConsoleMessage(std::string message);
        void PrepareFrame(const UI::ImGuiLayer& ui);
        void Render(
            const UI::ImGuiLayer& ui,
            RenderTargetView viewportImage = {},
            RenderTargetView gameImage = {});

        [[nodiscard]] Entity GetSelection() const noexcept { return m_Selection; }
        [[nodiscard]] const AssetCatalog& GetAssetCatalog() const noexcept { return m_Assets; }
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

    private:
        void RenderDockspace();
        void PollBuildCompletion();
        void BuildDockLayout(bool reset);
        [[nodiscard]] std::pair<int, int> ToPixelSize(PanelSize size) const noexcept;

        Scene* m_ActiveScene = nullptr;
        Entity m_Selection;
        std::filesystem::path m_ProjectRoot;
        std::filesystem::path m_LayoutFile;
        std::string m_LayoutFileUtf8;
        AssetCatalog m_Assets;
        std::vector<std::string> m_ConsoleMessages;
        std::vector<Scripting::BuildDiagnostic> m_BuildDiagnostics;
        std::future<Scripting::BuildResult> m_ActiveBuild;
        bool m_BuildInProgress = false;

        ViewportPanel m_ViewportPanel;
        GamePanel m_GamePanel;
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
