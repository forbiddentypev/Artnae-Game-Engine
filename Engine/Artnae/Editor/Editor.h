#pragma once

#include "AssetsBrowserPanel.h"
#include "ConsolePanel.h"
#include "InspectorPanel.h"
#include "ProjectSettingsPanel.h"
#include "SceneHierarchyPanel.h"
#include "ViewportPanel.h"

#include <UI/UI.h>

#include <array>
#include <filesystem>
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
        void AddConsoleMessage(std::string message);
        void Render(const UI::ImGuiLayer& ui);

        [[nodiscard]] Entity GetSelection() const noexcept { return m_Selection; }
        [[nodiscard]] const AssetCatalog& GetAssetCatalog() const noexcept { return m_Assets; }
        [[nodiscard]] bool SetPanelVisible(std::string_view panelName, bool visible) noexcept;

    private:
        void RenderDockspace();

        Scene* m_ActiveScene = nullptr;
        Entity m_Selection;
        std::filesystem::path m_ProjectRoot;
        AssetCatalog m_Assets;
        std::vector<std::string> m_ConsoleMessages;

        ViewportPanel m_ViewportPanel;
        SceneHierarchyPanel m_SceneHierarchyPanel;
        InspectorPanel m_InspectorPanel;
        AssetsBrowserPanel m_AssetsBrowserPanel;
        ConsolePanel m_ConsolePanel;
        ProjectSettingsPanel m_ProjectSettingsPanel;
        std::array<EditorPanel*, 6> m_Panels;
    };
}
