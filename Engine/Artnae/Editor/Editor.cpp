#include "Editor.h"

#include <imgui.h>

#include <utility>

namespace Artnae::Editor
{
    Editor::Editor()
        : m_Panels{
            &m_ViewportPanel,
            &m_SceneHierarchyPanel,
            &m_InspectorPanel,
            &m_AssetsBrowserPanel,
            &m_ConsolePanel,
            &m_ProjectSettingsPanel
        }
    {
    }

    void Editor::SetActiveScene(Scene* scene) noexcept
    {
        m_ActiveScene = scene;
        m_Selection = {};
    }

    bool Editor::SetProjectRoot(const std::filesystem::path& root, std::string* error)
    {
        if (root.empty())
        {
            m_ProjectRoot.clear();
            m_Assets.Clear();
            if (error)
                error->clear();
            return true;
        }

        AssetCatalog replacement;
        if (!replacement.Scan(root, error))
            return false;
        m_ProjectRoot = replacement.GetRoot();
        m_Assets = std::move(replacement);
        AddConsoleMessage("Project asset root loaded: " + m_ProjectRoot.string());
        return true;
    }

    void Editor::AddConsoleMessage(std::string message)
    {
        constexpr std::size_t MaximumConsoleMessages = 1000;
        if (m_ConsoleMessages.size() == MaximumConsoleMessages)
            m_ConsoleMessages.erase(m_ConsoleMessages.begin());
        m_ConsoleMessages.push_back(std::move(message));
    }

    void Editor::Render(const UI::ImGuiLayer& ui)
    {
        if (!ui.IsFrameActive())
            return;
        if (m_ActiveScene && !m_ActiveScene->GetRegistry().IsAlive(m_Selection))
            m_Selection = {};

        RenderDockspace();
        PanelContext context{
            .ActiveScene = m_ActiveScene,
            .Assets = &m_Assets,
            .ProjectRoot = &m_ProjectRoot,
            .Selection = &m_Selection,
            .ConsoleMessages = &m_ConsoleMessages
        };
        for (EditorPanel* panel : m_Panels)
        {
            if (panel->IsOpen())
                panel->Render(context);
        }
    }

    bool Editor::SetPanelVisible(std::string_view panelName, bool visible) noexcept
    {
        for (EditorPanel* panel : m_Panels)
        {
            if (panelName == panel->GetName())
            {
                panel->SetOpen(visible);
                return true;
            }
        }
        return false;
    }

    void Editor::RenderDockspace()
    {
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->Pos);
        ImGui::SetNextWindowSize(viewport->Size);
        ImGui::SetNextWindowViewport(viewport->ID);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoDocking |
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus |
            ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_NoBackground;
        ImGui::Begin("Artnae Editor Dockspace", nullptr, flags);
        ImGui::PopStyleVar(2);

        if (ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_DockingEnable)
            ImGui::DockSpace(ImGui::GetID("ArtnaeEditorDockspace"), ImVec2(0.0f, 0.0f),
                ImGuiDockNodeFlags_PassthruCentralNode);

        if (ImGui::BeginMenuBar())
        {
            if (ImGui::BeginMenu("Scene"))
            {
                if (ImGui::MenuItem("Create Entity") && m_ActiveScene)
                    m_Selection = m_ActiveScene->CreateEntity();
                if (ImGui::MenuItem("Delete Selected") && m_ActiveScene && m_Selection)
                {
                    m_ActiveScene->DestroyEntity(m_Selection);
                    m_Selection = {};
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Panels"))
            {
                for (EditorPanel* panel : m_Panels)
                {
                    bool visible = panel->IsOpen();
                    if (ImGui::MenuItem(panel->GetName(), nullptr, &visible))
                        panel->SetOpen(visible);
                }
                ImGui::EndMenu();
            }
            ImGui::EndMenuBar();
        }
        ImGui::End();
    }
}
