#include "Editor.h"

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <system_error>
#include <sstream>
#include <utility>

namespace Artnae::Editor
{
    namespace
    {
        constexpr const char* DockspaceName = "ArtnaeEditorDockspace";

        std::filesystem::path EnvironmentPath(const char* variable)
        {
            const char* value = std::getenv(variable);
            return value && *value ? std::filesystem::path{value} : std::filesystem::path{};
        }
    }

    Editor::Editor()
        : m_Panels{
            &m_ViewportPanel,
            &m_GamePanel,
            &m_SceneHierarchyPanel,
            &m_AssetTreePanel,
            &m_InspectorPanel,
            &m_AssetsBrowserPanel,
            &m_ConsolePanel,
            &m_ProjectSettingsPanel,
            &m_CodeEditorPanel
        }
    {
        m_ProjectSettingsPanel.SetOpen(false);
    }

    void Editor::SetActiveScene(Scene* scene) noexcept
    {
        m_ViewportController.CancelInteraction();
        m_ActiveScene = scene;
        m_Selection = {};
    }

    bool Editor::SetSelection(Entity entity) noexcept
    {
        if (entity && (!m_ActiveScene || !m_ActiveScene->GetRegistry().IsAlive(entity)))
            return false;
        if (m_Selection != entity)
        {
            m_ViewportController.CancelInteraction();
            m_Selection = entity;
        }
        return true;
    }

    bool Editor::SetProjectRoot(const std::filesystem::path& root, std::string* error)
    {
        if (error)
            error->clear();
        if (root.empty())
        {
            m_ProjectManager.CloseProject();
            m_TransientRegistry.Clear();
            return true;
        }

        AssetRegistry replacement;
        std::string scanError;
        if (!replacement.Initialize(root, ".artnae/assets.artdb", &scanError) ||
            !replacement.Scan(&scanError))
        {
            if (error)
                *error = scanError;
            return false;
        }
        m_ProjectManager.CloseProject();
        m_TransientRegistry = std::move(replacement);
        AddConsoleMessage("Transient project asset root loaded: " + m_TransientRegistry.GetRoot().string());
        for (const std::string& warning : m_TransientRegistry.GetWarnings())
            AddConsoleMessage(warning);
        return true;
    }

    void Editor::LogProjectWarnings(const Project& project)
    {
        for (const std::string& warning : project.GetWarnings())
            AddConsoleMessage(warning);
    }

    bool Editor::CreateProject(
        const std::filesystem::path& location,
        std::string_view projectName,
        std::string* error)
    {
        if (error)
            error->clear();
        std::string message;
        if (!m_ProjectManager.CreateProject(location, projectName, &message))
        {
            if (error)
                *error = message;
            return false;
        }
        m_TransientRegistry.Clear();
        const Project* project = m_ProjectManager.GetActiveProject();
        AddConsoleMessage("Created project: " + project->GetSettings().Name + " (" +
            project->GetProjectFilePath().string() + ")");
        LogProjectWarnings(*project);
        return true;
    }

    bool Editor::OpenProject(const std::filesystem::path& projectFile, std::string* error)
    {
        if (error)
            error->clear();
        std::string message;
        if (!m_ProjectManager.OpenProject(projectFile, &message))
        {
            if (error)
                *error = message;
            return false;
        }
        m_TransientRegistry.Clear();
        const Project* project = m_ProjectManager.GetActiveProject();
        AddConsoleMessage("Opened project: " + project->GetSettings().Name + " (" +
            project->GetProjectFilePath().string() + ")");
        LogProjectWarnings(*project);
        return true;
    }

    bool Editor::ImportFolder(
        const std::filesystem::path& folder,
        std::string_view projectName,
        std::string* error)
    {
        if (error)
            error->clear();
        std::string message;
        if (!m_ProjectManager.ImportFolder(folder, projectName, &message))
        {
            if (error)
                *error = message;
            return false;
        }
        m_TransientRegistry.Clear();
        const Project* project = m_ProjectManager.GetActiveProject();
        AddConsoleMessage("Imported project folder: " + project->GetRoot().string() + " as " +
            project->GetSettings().Name);
        LogProjectWarnings(*project);
        return true;
    }

    void Editor::CloseProject()
    {
        const bool hadProject = HasActiveProject() || IsTransientProjectRoot();
        m_ProjectManager.CloseProject();
        m_TransientRegistry.Clear();
        if (hadProject)
            AddConsoleMessage("Closed project.");
    }

    void Editor::ShowProjectHub(bool visible) noexcept
    {
        m_ProjectHub.SetVisible(visible);
    }

    bool Editor::IsProjectHubVisible() const noexcept
    {
        return m_ProjectHub.IsVisible();
    }

    void Editor::SetNativeWindowHandle(void* handle) noexcept
    {
        m_ProjectHub.SetNativeWindowHandle(handle);
    }

    bool Editor::HasActiveProject() const noexcept
    {
        return m_ProjectManager.HasActiveProject();
    }

    bool Editor::IsTransientProjectRoot() const noexcept
    {
        return m_TransientRegistry.IsInitialized();
    }

    Project* Editor::GetActiveProject() noexcept
    {
        return m_ProjectManager.GetActiveProject();
    }

    const Project* Editor::GetActiveProject() const noexcept
    {
        return m_ProjectManager.GetActiveProject();
    }

    AssetRegistry* Editor::GetAssetRegistry() noexcept
    {
        if (Project* project = m_ProjectManager.GetActiveProject())
            return &project->GetAssetRegistry();
        return m_TransientRegistry.IsInitialized() ? &m_TransientRegistry : nullptr;
    }

    const AssetRegistry* Editor::GetAssetRegistry() const noexcept
    {
        if (const Project* project = m_ProjectManager.GetActiveProject())
            return &project->GetAssetRegistry();
        return m_TransientRegistry.IsInitialized() ? &m_TransientRegistry : nullptr;
    }

    std::filesystem::path Editor::GetProjectRoot() const
    {
        const AssetRegistry* registry = GetAssetRegistry();
        return registry ? registry->GetRoot() : std::filesystem::path{};
    }

    std::filesystem::path Editor::GetDefaultLayoutFilePath()
    {
#ifdef _WIN32
        auto root = EnvironmentPath("APPDATA");
        if (root.empty())
            root = std::filesystem::current_path();
        return root / "Artnae" / "EditorLayout.ini";
#elif defined(__APPLE__)
        auto root = EnvironmentPath("HOME");
        if (root.empty())
            root = std::filesystem::current_path();
        return root / "Library" / "Application Support" / "Artnae" / "EditorLayout.ini";
#else
        auto root = EnvironmentPath("XDG_CONFIG_HOME");
        if (root.empty())
        {
            root = EnvironmentPath("HOME");
            if (!root.empty())
                root /= ".config";
        }
        if (root.empty())
            root = std::filesystem::current_path();
        return root / "Artnae" / "EditorLayout.ini";
#endif
    }

    bool Editor::SetLayoutFile(const std::filesystem::path& path, std::string* error)
    {
        if (error)
            error->clear();
        if (path.empty())
        {
            if (error)
                *error = "Editor layout path cannot be empty.";
            return false;
        }
        std::error_code filesystemError;
        const auto parent = path.parent_path();
        if (!parent.empty())
            std::filesystem::create_directories(parent, filesystemError);
        if (filesystemError)
        {
            if (error)
                *error = "Could not create the editor configuration directory: " + filesystemError.message();
            return false;
        }
        m_LayoutFile = path;
        m_LayoutFileUtf8 = m_LayoutFile.string();
        if (ImGui::GetCurrentContext())
            ImGui::GetIO().IniFilename = m_LayoutFileUtf8.c_str();
        return true;
    }

    void Editor::AddConsoleMessage(std::string message)
    {
        constexpr std::size_t MaximumConsoleMessages = 1000;
        if (m_ConsoleMessages.size() == MaximumConsoleMessages)
            m_ConsoleMessages.erase(m_ConsoleMessages.begin());
        m_ConsoleMessages.push_back(std::move(message));
    }

    std::pair<int, int> Editor::ToPixelSize(PanelSize size) const noexcept
    {
        if (!std::isfinite(size.Width) || !std::isfinite(size.Height) || size.Width <= 1.0f || size.Height <= 1.0f)
            return {};
        const auto width = std::clamp(std::lround(size.Width * m_FramebufferScaleX), 1L, 16384L);
        const auto height = std::clamp(std::lround(size.Height * m_FramebufferScaleY), 1L, 16384L);
        return {static_cast<int>(width), static_cast<int>(height)};
    }

    std::pair<int, int> Editor::GetViewportRenderSize() const noexcept
    {
        return ToPixelSize(m_ViewportContentSize);
    }

    std::pair<int, int> Editor::GetGameRenderSize() const noexcept
    {
        return ToPixelSize(m_GameContentSize);
    }

    void Editor::TriggerProjectBuild()
    {
        const std::filesystem::path root = GetProjectRoot();
        if (root.empty() || m_BuildInProgress)
            return;

        m_BuildDiagnostics.clear();
        AddConsoleMessage("Starting project build...");
        Scripting::ScriptEngine engine(root);
        m_ActiveBuild = engine.BuildCurrentProjectAsync();
        m_BuildInProgress = true;
    }

    void Editor::PollBuildCompletion()
    {
        if (!m_BuildInProgress || !m_ActiveBuild.valid())
            return;
        if (m_ActiveBuild.wait_for(std::chrono::milliseconds(0)) != std::future_status::ready)
            return;

        Scripting::BuildResult result = m_ActiveBuild.get();
        m_BuildInProgress = false;
        m_BuildDiagnostics = std::move(result.Diagnostics);

        AddConsoleMessage(result.Success ? "Build succeeded." : "Build failed.");
        if (!result.Output.empty())
        {
            std::istringstream stream(result.Output);
            std::string line;
            while (std::getline(stream, line))
                AddConsoleMessage(line);
        }
    }

    void Editor::PrepareFrame(const UI::ImGuiLayer& ui)
    {
        if (!ui.IsFrameActive())
            return;
        PollBuildCompletion();
        m_ProjectHub.PollNativeDialog();
        ApplyArtnaeTheme();
        if (m_ActiveScene && m_Selection && !m_ActiveScene->GetRegistry().IsAlive(m_Selection))
        {
            m_ViewportController.CancelInteraction();
            m_Selection = {};
        }
        if (!m_LayoutFileUtf8.empty())
            ImGui::GetIO().IniFilename = m_LayoutFileUtf8.c_str();

        const ImVec2 framebufferScale = ImGui::GetIO().DisplayFramebufferScale;
        m_FramebufferScaleX = framebufferScale.x > 0.0f ? framebufferScale.x : 1.0f;
        m_FramebufferScaleY = framebufferScale.y > 0.0f ? framebufferScale.y : 1.0f;
        RenderDockspace();
        m_ViewportContentSize = m_ViewportPanel.MeasureContent();
        m_GameContentSize = m_GamePanel.MeasureContent();
    }

    void Editor::Render(
        const UI::ImGuiLayer& ui,
        RenderTargetView viewportImage,
        RenderTargetView gameImage,
        float deltaSeconds)
    {
        if (!ui.IsFrameActive())
            return;
        PanelContext context{
            .ActiveScene = m_ActiveScene,
            .ActiveProject = GetActiveProject(),
            .Assets = GetAssetRegistry(),
            .Selection = &m_Selection,
            .ConsoleMessages = &m_ConsoleMessages,
            .BuildDiagnostics = &m_BuildDiagnostics,
            .CodeEditor = &m_CodeEditorPanel,
            .ViewportImage = viewportImage,
            .GameImage = gameImage,
            .Viewport = &m_ViewportController,
            .ActiveRenderer = m_ActiveRenderer,
            .DeltaSeconds = deltaSeconds
        };
        m_GamePanel.Render(context);
        m_ViewportPanel.Render(context);
        for (EditorPanel* panel : m_Panels)
        {
            if (panel == &m_GamePanel || panel == &m_ViewportPanel || !panel->IsOpen())
                continue;
            panel->Render(context);
        }
        m_ProjectHub.Render(*this);
    }

    bool Editor::InitializeViewportRenderer(Renderer& renderer, std::string* error)
    {
        if (!m_ViewportRenderer.Initialize(renderer, error))
        {
            m_ActiveRenderer = m_ViewportRenderer.IsInitialized() ? &renderer : nullptr;
            if (error && !error->empty())
                AddConsoleMessage("Viewport renderer initialization failed: " + *error);
            return false;
        }
        m_ActiveRenderer = &renderer;
        return true;
    }

    bool Editor::InitializeViewportRenderer(
        Renderer& renderer,
        const ViewportEnvironmentSettings& settings,
        std::string* error)
    {
        if (!m_ViewportRenderer.Initialize(renderer, settings, error))
        {
            m_ActiveRenderer = m_ViewportRenderer.IsInitialized() ? &renderer : nullptr;
            if (error && !error->empty())
                AddConsoleMessage("Viewport renderer initialization failed: " + *error);
            return false;
        }
        m_ActiveRenderer = &renderer;
        return true;
    }

    void Editor::ShutdownViewportRenderer(Renderer& renderer) noexcept
    {
        m_ViewportController.CancelInteraction();
        m_ViewportRenderer.Shutdown(renderer);
        if (m_ActiveRenderer == &renderer)
            m_ActiveRenderer = nullptr;
    }

    bool Editor::RenderViewport(Renderer& renderer, RenderTargetHandle target, std::string* error)
    {
        std::string localError;
        if (!m_ViewportRenderer.Render(
                renderer, target, m_ActiveScene, m_ViewportController, &localError, m_Selection))
        {
            m_ViewportController.CancelInteraction();
            if (error)
                *error = localError;
            else if (!localError.empty())
                AddConsoleMessage("Viewport render failed: " + localError);
            return false;
        }
        if (error)
            error->clear();
        return true;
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

    void Editor::ResetLayout() noexcept
    {
        m_ResetLayoutRequested = true;
    }

    void Editor::BuildDockLayout(bool reset)
    {
        const ImGuiID dockspaceId = ImGui::GetID(DockspaceName);
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        if (!reset && ImGui::DockBuilderGetNode(dockspaceId))
            return;

        ImGui::DockBuilderRemoveNode(dockspaceId);
        ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodePos(dockspaceId, viewport->Pos);
        ImGui::DockBuilderSetNodeSize(dockspaceId, viewport->Size);

        ImGuiID left = 0;
        ImGuiID centerRight = 0;
        ImGui::DockBuilderSplitNode(dockspaceId, ImGuiDir_Left, 0.14f, &left, &centerRight);
        ImGuiID right = 0;
        ImGuiID center = 0;
        ImGui::DockBuilderSplitNode(centerRight, ImGuiDir_Right, 0.17f, &right, &center);
        ImGuiID leftBottom = 0;
        ImGuiID leftTop = 0;
        ImGui::DockBuilderSplitNode(left, ImGuiDir_Down, 0.50f, &leftBottom, &leftTop);
        ImGuiID centerBottom = 0;
        ImGuiID centerTop = 0;
        ImGui::DockBuilderSplitNode(center, ImGuiDir_Down, 0.35f, &centerBottom, &centerTop);

        ImGui::DockBuilderDockWindow("Hierarchy", leftTop);
        ImGui::DockBuilderDockWindow("Asset Tree", leftBottom);
        ImGui::DockBuilderDockWindow("Inspector", right);
        ImGui::DockBuilderDockWindow("Game", centerTop);
        ImGui::DockBuilderDockWindow("Viewport", centerTop);
        ImGui::DockBuilderDockWindow("Console", centerBottom);
        ImGui::DockBuilderDockWindow("Asset Browser", centerBottom);
        ImGui::DockBuilderDockWindow("C++ Editor", centerBottom);
        m_CodeEditorPanel.SetDefaultDockId(centerBottom);
        ImGui::DockBuilderFinish(dockspaceId);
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

        if (ImGui::BeginMenuBar())
        {
            if (ImGui::BeginMenu("Project"))
            {
                if (ImGui::MenuItem("New Project..."))
                {
                    m_ProjectHub.ShowCreateTab();
                    m_ProjectHub.SetVisible(true);
                }
                if (ImGui::MenuItem("Open Project..."))
                {
                    m_ProjectHub.ShowOpenTab();
                    m_ProjectHub.SetVisible(true);
                }
                if (ImGui::MenuItem("Import Folder..."))
                {
                    m_ProjectHub.ShowImportTab();
                    m_ProjectHub.SetVisible(true);
                }
                ImGui::Separator();
                bool hubVisible = m_ProjectHub.IsVisible();
                if (ImGui::MenuItem("Project Hub", nullptr, &hubVisible))
                    m_ProjectHub.SetVisible(hubVisible);
                if (ImGui::MenuItem("Close Project", nullptr, false,
                        HasActiveProject() || IsTransientProjectRoot()))
                {
                    CloseProject();
                }
                ImGui::EndMenu();
            }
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
            if (ImGui::BeginMenu("Build"))
            {
                const std::filesystem::path projectRoot = GetProjectRoot();
                const char* buildLabel = m_BuildInProgress ? "Building Project..." : "Build Current Project";
                if (ImGui::MenuItem(buildLabel, nullptr, false, !projectRoot.empty() && !m_BuildInProgress))
                    TriggerProjectBuild();

                if (ImGui::MenuItem("Generate Reflection Metadata", nullptr, false, !projectRoot.empty() && !m_BuildInProgress))
                {
                    Scripting::ScriptEngine engine(projectRoot);
                    const auto result = engine.GenerateProjectReflection(projectRoot);
                    m_BuildDiagnostics = result.Diagnostics;
                    AddConsoleMessage(result.Success
                        ? "Reflection metadata generation succeeded."
                        : "Reflection metadata generation failed.");
                    if (!result.Output.empty())
                    {
                        std::istringstream stream(result.Output);
                        std::string line;
                        while (std::getline(stream, line))
                            AddConsoleMessage(line);
                    }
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
                if (ImGui::MenuItem("Reset Layout"))
                    m_ResetLayoutRequested = true;
                ImGui::EndMenu();
            }
            ImGui::EndMenuBar();
        }

        BuildDockLayout(m_ResetLayoutRequested);
        m_ResetLayoutRequested = false;
        if (ImGui::GetIO().ConfigFlags & ImGuiConfigFlags_DockingEnable)
            ImGui::DockSpace(ImGui::GetID(DockspaceName), ImVec2(0.0f, 0.0f),
                ImGuiDockNodeFlags_PassthruCentralNode);
        ImGui::End();
    }
}
