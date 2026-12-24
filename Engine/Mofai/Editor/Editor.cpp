#include "Editor.h"
#include "MaterialAuthoring.h"

#include <Runtime/RuntimeComponents.h>
#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <system_error>
#include <sstream>
#include <cmath>
#include <utility>

namespace Mofai::Editor
{
    namespace
    {
        constexpr const char* DockspaceName = "MofaiEditorDockspace";
        // Increment when the default dock layout changes so persisted layouts migrate once.
        constexpr const char* LayoutSchemaVersion = "2";
        constexpr const char* LayoutVersionSuffix = ".version";

        constexpr std::array<const char*, 13> PanelNames = {
            "Viewport",
            "Game",
            "Hierarchy",
            "Asset Tree",
            "Inspector",
            "Asset Browser",
            "Console",
            "Audio Mixer",
            "Particle Preview",
            "Navigation",
            "Terrain",
            "Project Settings",
            "C++ Editor"
        };

        std::filesystem::path EnvironmentPath(const char* variable)
        {
            const char* value = std::getenv(variable);
            return value && *value ? std::filesystem::path{value} : std::filesystem::path{};
        }

        std::filesystem::path LayoutVersionPath(const std::filesystem::path& layoutFile)
        {
            std::filesystem::path versionFile = layoutFile;
            versionFile += LayoutVersionSuffix;
            return versionFile;
        }

        Transform RelativeModelTransform(const Transform& rootWorld, const Transform& meshWorld)
        {
            return TransformFromMatrix(glm::inverse(rootWorld.GetMatrix()) * meshWorld.GetMatrix());
        }
    }

    Editor::Editor()
        : m_Panels{
            &m_ViewportPanel,
            &m_SceneHierarchyPanel,
            &m_AssetTreePanel,
            &m_InspectorPanel,
            &m_AssetsBrowserPanel,
            &m_ConsolePanel,
            &m_ProjectSettingsPanel,
            &m_AudioMixerPanel,
            &m_ParticlePreviewPanel,
            &m_NavigationPanel,
            &m_TerrainPanel
        }
    {
        m_ProjectSettingsPanel.SetOpen(false);
        m_AudioMixerPanel.SetOpen(false);
        m_ParticlePreviewPanel.SetOpen(false);
        m_NavigationPanel.SetOpen(false);
        m_TerrainPanel.SetOpen(false);
        // The Asset Tree is opt-in from the Panels menu; the Asset Browser stays in the default workspace.
        m_AssetTreePanel.SetOpen(false);
    }

    Editor::~Editor()
    {
        StopPlay();
        m_EditRuntime.reset();
        if (m_ActiveRenderer)
        {
            m_AssetsBrowserPanel.ReleaseGraphicsResources(*m_ActiveRenderer);
            m_InspectorPanel.ReleaseGraphicsResources(*m_ActiveRenderer);
        }
        else
        {
            m_AssetsBrowserPanel.ReleaseGraphicsResources();
            m_InspectorPanel.ReleaseGraphicsResources();
        }
    }

    void Editor::SetActiveScene(Scene* scene) noexcept
    {
        StopPlay();
        m_EditRuntime.reset();
        m_ViewportController.CancelInteraction();
        m_ObjectCreationWindow.Close();
        m_EditScene = m_ActiveScene = scene;
        m_SceneFile.clear();
        m_Selection = {};
    }

    bool Editor::StartPlay(std::string* error)
    {
        if (m_PlayState == PlayState::Paused)
        {
            m_PlayRuntime->SetPaused(false);
            m_PlayState = PlayState::Playing;
            return true;
        }
        if (m_PlayState == PlayState::Playing) return true;
        auto* assets = GetAssetRegistry();
        if (!m_EditScene || !m_ActiveRenderer || !m_ActiveRenderer->IsReady() || !assets)
        {
            if (error) *error = "Open a project and initialize the renderer before playing.";
            return false;
        }
        RegisterRuntimeComponents();
        std::stringstream snapshot;
        std::string message;
        auto scene = std::make_unique<Scene>();
        std::vector<std::string> warnings;
        if (!m_EditScene->Save(snapshot, &message) || !scene->Load(snapshot, &message, &warnings))
        {
            if (error) *error = message;
            return false;
        }
        if (!warnings.empty())
        {
            if (error) *error = warnings.front();
            return false;
        }
        auto runtime = std::make_unique<SceneRuntime>();
        if (!runtime->Initialize(*scene, *m_ActiveRenderer, *assets, GetProjectRoot(), {}, &message))
        {
            if (error) *error = message;
            return false;
        }
        m_ViewportController.CancelInteraction();
        m_ObjectCreationWindow.Close();
        m_EditSelection = m_Selection;
        m_Selection = {};
        m_PlayScene = std::move(scene);
        m_PlayRuntime = std::move(runtime);
        m_ActiveScene = m_PlayScene.get();
        m_PlayAccumulator = 0;
        m_PlayState = PlayState::Playing;
        GamePanel& gamePanel = EnsureGamePanel();
        if (!gamePanel.IsOpen())
            gamePanel.RequestPanelRedock();
        gamePanel.SetOpen(true);
        AddConsoleMessage("Play started.");
        if (error) error->clear();
        return true;
    }

    void Editor::PausePlay()
    {
        if (m_PlayState != PlayState::Playing) return;
        m_PlayRuntime->SetPaused(true);
        m_PlayState = PlayState::Paused;
    }

    void Editor::StopPlay() noexcept
    {
        if (m_PlayState == PlayState::Editing) return;
        m_ViewportController.CancelInteraction();
        m_PlayRuntime.reset();
        m_PlayScene.reset();
        m_ActiveScene = m_EditScene;
        m_Selection = m_EditScene && m_EditScene->GetRegistry().IsAlive(m_EditSelection) ? m_EditSelection : Entity{};
        m_EditSelection = {};
        m_PlayAccumulator = 0;
        m_PlayState = PlayState::Editing;
    }

    void Editor::TickPlay(float seconds)
    {
        if (!std::isfinite(seconds)) return;
        if (m_PlayState == PlayState::Editing)
        {
            m_PreviewRetry -= std::max(seconds, 0.0f);
            if (!m_EditRuntime && m_PreviewRetry <= 0 && m_EditScene && m_ActiveRenderer && GetAssetRegistry())
            {
                auto preview = std::make_unique<SceneRuntime>();
                std::string error;
                if (preview->Initialize(*m_EditScene, *m_ActiveRenderer, *GetAssetRegistry(), GetProjectRoot(),
                        {.Audio = false}, &error))
                {
                    m_EditRuntime = std::move(preview);
                    m_PreviewErrorReported = false;
                }
                else
                {
                    if (!m_PreviewErrorReported) AddConsoleMessage("Scene preview failed: " + error);
                    m_PreviewErrorReported = true;
                    m_PreviewRetry = 2.0f;
                }
            }
            if (m_EditRuntime)
            {
                std::string error;
                if (!m_EditRuntime->Update(0, &error))
                {
                    m_EditRuntime.reset();
                    m_PreviewRetry = 2.0f;
                    if (!m_PreviewErrorReported) AddConsoleMessage("Scene preview failed: " + error);
                    m_PreviewErrorReported = true;
                }
            }
            return;
        }
        if (m_PlayState != PlayState::Playing) return;
        constexpr float fixed = 1.0f / 60.0f;
        const float dt = std::clamp(seconds, 0.0f, 0.25f);
        m_PlayAccumulator += dt;
        std::string error;
        while (m_PlayAccumulator >= fixed)
        {
            if (!m_PlayRuntime->StepFixed(fixed, &error)) break;
            m_PlayAccumulator -= fixed;
        }
        if (error.empty() && m_PlayRuntime->Update(dt, &error)) return;
        StopPlay();
        AddConsoleMessage("Play stopped: " + error);
    }

    void Editor::DrawPlayScene(int width, int height)
    {
        if (m_PlayRuntime) m_PlayRuntime->Draw(width, height);
    }

    bool Editor::OpenScene(const std::filesystem::path& file, std::string* error)
    {
        if (!m_EditScene || m_PlayState != PlayState::Editing)
        { if (error) *error = "Stop Play Mode before opening a scene."; return false; }
        RegisterRuntimeComponents();
        Scene validation;
        std::vector<std::string> warnings;
        if (!validation.LoadFromFile(file, error, &warnings)) return false;
        m_EditRuntime.reset();
        m_PreviewRetry = 0;
        m_PreviewErrorReported = false;
        if (!m_EditScene->LoadFromFile(file, error)) return false;
        for (const auto& warning : warnings) AddConsoleMessage(warning);
        m_ViewportController.CancelInteraction();
        m_Selection = {};
        m_SceneFile = file;
        return true;
    }

    bool Editor::SaveScene(std::string* error)
    {
        if (!m_EditScene || m_PlayState != PlayState::Editing || GetProjectRoot().empty())
        { if (error) *error = "An editable scene and project are required."; return false; }
        auto file = m_SceneFile.empty() ? GetProjectRoot() / "scenes/Untitled.scene" : m_SceneFile;
        std::error_code ec;
        std::filesystem::create_directories(file.parent_path(), ec);
        if (ec) { if (error) *error = ec.message(); return false; }
        RegisterRuntimeComponents();
        if (!m_EditScene->SaveToFile(file, error)) return false;
        m_SceneFile = file;
        if (auto* assets = GetAssetRegistry())
        {
            std::string registryError;
            if (!assets->Scan(&registryError) || !assets->Save(&registryError))
                AddConsoleMessage("Scene saved, but asset registry refresh failed: " + registryError);
        }
        AddConsoleMessage("Saved scene: " + file.string());
        return true;
    }

    void Editor::LoadProjectScene()
    {
        if (!m_EditScene) return;
        m_EditRuntime.reset();
        m_PreviewRetry = 0;
        m_PreviewErrorReported = false;
        m_EditScene->Clear();
        m_Selection = {};
        m_SceneFile.clear();
        if (const auto* project = GetActiveProject(); project && !project->GetSettings().StartupScene.empty())
        {
            std::string error;
            if (!OpenScene(project->GetRoot() / project->GetSettings().StartupScene, &error))
                AddConsoleMessage("Could not open startup scene: " + error);
        }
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

    bool Editor::CreatePrimitive(PrimitiveType type, std::string* error)
    {
        if (error)
            error->clear();
        if (m_PlayState != PlayState::Editing || !m_EditScene || m_ActiveScene != m_EditScene)
        {
            if (error)
                *error = "Primitives can only be created in Edit Mode.";
            return false;
        }

        AssetRegistry* assets = GetAssetRegistry();
        if (!assets || !assets->IsInitialized())
        {
            if (error)
                *error = "Open a project before creating primitives.";
            return false;
        }

        PrimitiveAssetIds assetIds;
        std::string message;
        if (!EnsurePrimitiveAssets(*assets, type, assetIds, &message))
        {
            if (error)
                *error = message;
            return false;
        }

        const Entity entity = m_EditScene->CreateEntity(std::string{GetPrimitiveDefaultName(type)});
        auto& registry = m_EditScene->GetRegistry();
        registry.Get<Transform>(entity).Position = GetPrimitiveDefaultPosition(type);
        RenderableComponent renderable;
        renderable.Model = assetIds.Model;
        renderable.Material = assetIds.Material;
        renderable.MeshIndex = 0;
        registry.Emplace<RenderableComponent>(entity, renderable);
        (void)SetSelection(entity);
        AddConsoleMessage("Created primitive: " + std::string{GetPrimitiveDisplayName(type)});
        return true;
    }

    bool Editor::SpawnModel(const AssetId& modelAsset, std::string* error)
    {
        if (error)
            error->clear();
        if (m_PlayState != PlayState::Editing || !m_EditScene || m_ActiveScene != m_EditScene)
        {
            if (error)
                *error = "Models can only be spawned in Edit Mode.";
            return false;
        }

        AssetRegistry* assets = GetAssetRegistry();
        if (!assets || !assets->IsInitialized())
        {
            if (error)
                *error = "Open a project before spawning model assets.";
            return false;
        }
        const AssetRecord* modelRecord = assets->Find(modelAsset);
        if (!modelRecord || modelRecord->Type != AssetType::Model)
        {
            if (error)
                *error = "The selected asset is not a registered model.";
            return false;
        }
        const std::filesystem::path modelRelativePath = modelRecord->RelativePath;

        ResourceManager resources;
        resources.Initialize(assets, assets->GetRoot());
        std::string message;
        const ResourceHandle modelHandle = resources.LoadAsset<ModelData>(modelAsset, &message);
        if (!modelHandle)
        {
            if (error)
                *error = "Could not import model '" + modelRelativePath.generic_string() +
                    "': " + message;
            return false;
        }
        const ModelData* model = resources.Get<ModelData>(modelHandle);
        const std::size_t meshCount = model
            ? model->Meshes.size() + model->SkinnedMeshes.size()
            : 0;
        if (meshCount == 0)
        {
            (void)resources.Release(modelHandle);
            if (error)
                *error = "The selected model contains no renderable meshes.";
            return false;
        }

        AssetId materialAsset;
        if (!EnsureDefaultPrimitiveMaterial(*assets, materialAsset, &message))
        {
            (void)resources.Release(modelHandle);
            if (error)
                *error = "Could not prepare a material for the model: " + message;
            return false;
        }

        std::vector<AssetId> importedMaterials;
        if (!PrepareImportedModelMaterials(
                *assets, modelRelativePath, *model, materialAsset, importedMaterials, &message))
        {
            (void)resources.Release(modelHandle);
            if (error)
                *error = "Could not import materials for model '" +
                    modelRelativePath.generic_string() + "': " + message;
            return false;
        }
        const auto materialFor = [&](int materialIndex) -> AssetId {
            if (materialIndex >= 0 &&
                static_cast<std::size_t>(materialIndex) < importedMaterials.size() &&
                importedMaterials[static_cast<std::size_t>(materialIndex)].IsValid())
                return importedMaterials[static_cast<std::size_t>(materialIndex)];
            return materialAsset;
        };

        std::string rootName = modelRelativePath.stem().string();
        if (rootName.empty())
            rootName = "Model";
        const Entity root = m_EditScene->CreateEntity(rootName);
        auto& registry = m_EditScene->GetRegistry();
        std::vector<Entity> created{root};
        const auto addRenderable = [&](Entity entity, std::uint32_t meshIndex, bool skinned,
                                       const AssetId& meshMaterial) {
            RenderableComponent renderable;
            renderable.Model = modelAsset;
            renderable.Material = meshMaterial.IsValid() ? meshMaterial : materialAsset;
            renderable.MeshIndex = meshIndex;
            renderable.Skinned = skinned;
            registry.Emplace<RenderableComponent>(entity, renderable);
        };
        bool rootAssigned = false;
        Transform rootWorld;
        const auto applyMeshTransform = [&](Entity entity, const Transform& meshWorld) {
            if (!rootAssigned)
            {
                rootWorld = meshWorld;
                registry.Get<Transform>(entity) = rootWorld;
            }
            else
                registry.Get<Transform>(entity) = RelativeModelTransform(rootWorld, meshWorld);
            rootAssigned = true;
        };
        for (std::size_t index = 0; index < model->Meshes.size(); ++index)
        {
            const Entity entity = rootAssigned
                ? m_EditScene->CreateEntity(rootName + " [Mesh " + std::to_string(index) + "]")
                : root;
            if (rootAssigned)
            {
                created.push_back(entity);
                if (!m_EditScene->SetParent(entity, root))
                {
                    message = "Could not attach an imported mesh to its model root.";
                    break;
                }
            }
            applyMeshTransform(entity, model->Meshes[index].NodeTransform);
            addRenderable(entity, static_cast<std::uint32_t>(index), false,
                materialFor(model->Meshes[index].MaterialIndex));
        }
        if (message.empty())
        {
            for (std::size_t index = 0; index < model->SkinnedMeshes.size(); ++index)
            {
                const Entity entity = rootAssigned
                    ? m_EditScene->CreateEntity(rootName + " [Skinned Mesh " +
                        std::to_string(index) + "]")
                    : root;
                if (rootAssigned)
                {
                    created.push_back(entity);
                    if (!m_EditScene->SetParent(entity, root))
                    {
                        message = "Could not attach an imported skinned mesh to its model root.";
                        break;
                    }
                }
                applyMeshTransform(entity, model->SkinnedMeshes[index].Mesh.NodeTransform);
                addRenderable(entity, static_cast<std::uint32_t>(index), true,
                    materialFor(model->SkinnedMeshes[index].Mesh.MaterialIndex));
            }
        }
        (void)resources.Release(modelHandle);
        if (!message.empty())
        {
            for (const Entity entity : created)
                (void)m_EditScene->DestroyEntity(entity);
            if (error)
                *error = message;
            return false;
        }

        (void)SetSelection(root);
        AddConsoleMessage("Spawned model: " + modelRelativePath.generic_string());
        return true;
    }

    void Editor::NotifyMaterialChanged() noexcept
    {
        m_EditRuntime.reset();
        m_PreviewRetry = 0.0f;
        m_PreviewErrorReported = false;
    }

    bool Editor::CreateEmptyEntity(std::string* error)
    {
        if (error)
            error->clear();
        if (m_PlayState != PlayState::Editing || !m_EditScene || m_ActiveScene != m_EditScene)
        {
            if (error)
                *error = "Entities can only be created in Edit Mode.";
            return false;
        }

        const Entity entity = m_EditScene->CreateEntity();
        (void)SetSelection(entity);
        AddConsoleMessage("Created empty entity.");
        return true;
    }

    bool Editor::SetProjectRoot(const std::filesystem::path& root, std::string* error)
    {
        StopPlay();
        m_EditRuntime.reset();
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
        if (!replacement.Initialize(root, ".mofai/assets.artdb", &scanError) ||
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
        StopPlay();
        m_EditRuntime.reset();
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
        LoadProjectScene();
        MarkProjectHubCloseRequested();
        return true;
    }

    bool Editor::OpenProject(const std::filesystem::path& projectFile, std::string* error)
    {
        StopPlay();
        m_EditRuntime.reset();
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
        LoadProjectScene();
        MarkProjectHubCloseRequested();
        return true;
    }

    bool Editor::ImportFolder(
        const std::filesystem::path& folder,
        std::string_view projectName,
        std::string* error)
    {
        StopPlay();
        m_EditRuntime.reset();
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
        LoadProjectScene();
        MarkProjectHubCloseRequested();
        return true;
    }

    void Editor::CloseProject()
    {
        StopPlay();
        m_EditRuntime.reset();
        const bool hadProject = HasActiveProject() || IsTransientProjectRoot();
        m_ProjectManager.CloseProject();
        m_TransientRegistry.Clear();
        m_ObjectCreationWindow.Close();
        if (m_EditScene) m_EditScene->Clear();
        m_SceneFile.clear();
        m_Selection = {};
        if (hadProject)
            AddConsoleMessage("Closed project.");
    }

    void Editor::ShowProjectHub(bool visible) noexcept
    {
        if (visible)
        {
            GetOrCreateProjectHub().SetVisible(true);
            return;
        }
        if (m_ProjectHub)
            m_ProjectHub->SetVisible(false);
    }

    bool Editor::IsProjectHubVisible() const noexcept
    {
        return m_ProjectHub && m_ProjectHub->IsVisible();
    }

    void Editor::SetNativeWindowHandle(void* handle) noexcept
    {
        m_NativeWindowHandle = handle;
        if (m_ProjectHub)
            m_ProjectHub->SetNativeWindowHandle(handle);
    }

    ProjectHub& Editor::GetOrCreateProjectHub()
    {
        if (!m_ProjectHub)
        {
            m_ProjectHub = std::make_unique<ProjectHub>();
            m_ProjectHub->SetNativeWindowHandle(m_NativeWindowHandle);
        }
        return *m_ProjectHub;
    }

    void Editor::MarkProjectHubCloseRequested() noexcept
    {
        if (m_ProjectHub)
            m_ProjectHubCloseRequested = true;
    }

    void Editor::PollProjectHubLifecycle() noexcept
    {
        if (!m_ProjectHubCloseRequested)
            return;
        m_ProjectHubCloseRequested = false;
        m_ProjectHub.reset();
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
        return root / "Mofai" / "EditorLayout.ini";
#elif defined(__APPLE__)
        auto root = EnvironmentPath("HOME");
        if (root.empty())
            root = std::filesystem::current_path();
        return root / "Library" / "Application Support" / "Mofai" / "EditorLayout.ini";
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
        return root / "Mofai" / "EditorLayout.ini";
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

        const std::filesystem::path versionPath = LayoutVersionPath(path);
        std::string layoutVersion;
        {
            std::ifstream versionInput(versionPath, std::ios::binary);
            if (versionInput)
                std::getline(versionInput, layoutVersion);
        }
        if (layoutVersion != LayoutSchemaVersion)
        {
            // Persisted layouts from an older schema would otherwise keep the old default docking.
            std::error_code removeError;
            if (std::filesystem::exists(path, removeError) && !removeError)
            {
                std::filesystem::remove(path, removeError);
                if (removeError)
                {
                    if (error)
                        *error = "Could not migrate the editor layout file: " + removeError.message();
                    return false;
                }
            }
            std::ofstream versionOutput(versionPath, std::ios::binary | std::ios::trunc);
            versionOutput << LayoutSchemaVersion << '\n';
            if (!versionOutput)
            {
                if (error)
                    *error = "Could not write the editor layout version: " + versionPath.string();
                return false;
            }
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
        GamePanel& gamePanel = EnsureGamePanel();
        if (!gamePanel.IsOpen())
            gamePanel.RequestPanelRedock();
        gamePanel.SetOpen(true);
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
        PollProjectHubLifecycle();
        if (m_ProjectHub)
            m_ProjectHub->PollNativeDialog();
        ApplyMofaiTheme();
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
        // The Project Hub is the first interface; the workspace is only laid out behind it.
        if (IsProjectHubVisible())
        {
            m_ViewportContentSize = {};
            m_GameContentSize = {};
            return;
        }
        RenderDockspace();
        m_ViewportContentSize = m_ViewportPanel.MeasureContent();
        m_GameContentSize = m_GamePanel ? m_GamePanel->MeasureContent() : PanelSize{};
    }

    void Editor::Render(
        const UI::ImGuiLayer& ui,
        RenderTargetView viewportImage,
        RenderTargetView gameImage,
        float deltaSeconds)
    {
        if (!ui.IsFrameActive())
            return;
        if (m_ProjectHub && m_ProjectHub->IsVisible())
        {
            // Hub-first interface: render only the hub; a successful project op destroys it.
            m_ProjectHub->Render(*this);
            PollProjectHubLifecycle();
            return;
        }
        if (m_PlayState == PlayState::Editing && HasActiveProject() &&
            ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_S))
        {
            std::string error;
            if (!SaveScene(&error))
                AddConsoleMessage("Save scene failed: " + error);
        }
        PanelContext context{
            .Owner = this,
            .ActiveScene = m_ActiveScene,
            .ActiveProject = GetActiveProject(),
            .Assets = GetAssetRegistry(),
            .Selection = &m_Selection,
            .ConsoleMessages = &m_ConsoleMessages,
            .BuildDiagnostics = &m_BuildDiagnostics,
            .ViewportImage = viewportImage,
            .GameImage = gameImage,
            .Viewport = &m_ViewportController,
            .ActiveRenderer = m_ActiveRenderer,
            .DeltaSeconds = deltaSeconds
        };
        m_ViewportPanel.Render(context);
        if (m_GamePanel)
            m_GamePanel->Render(context);
        for (EditorPanel* panel : m_Panels)
        {
            if (panel == &m_ViewportPanel || !panel->IsOpen())
                continue;
            panel->Render(context);
        }
        m_ObjectCreationWindow.Render(context);
        if (m_CodeEditorPanel)
            m_CodeEditorPanel->Render(context);
        PollEditorPanelLifecycle();
        if (m_ProjectHub)
            m_ProjectHub->Render(*this);
        PollProjectHubLifecycle();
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
        StopPlay();
        m_EditRuntime.reset();
        m_AssetsBrowserPanel.ReleaseGraphicsResources(renderer);
        m_InspectorPanel.ReleaseGraphicsResources(renderer);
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

    GamePanel& Editor::EnsureGamePanel()
    {
        if (!m_GamePanel)
        {
            m_GamePanel = std::make_unique<GamePanel>();
            m_GamePanel->SetPanelDockId(m_GameDockId);
            m_GamePanel->SetOpen(true);
            m_GamePanel->RequestPanelRedock();
        }
        return *m_GamePanel;
    }

    CodeEditorPanel& Editor::GetOrCreateCodeEditorPanel()
    {
        if (!m_CodeEditorPanel)
        {
            m_CodeEditorPanel = std::make_unique<CodeEditorPanel>();
            m_CodeEditorPanel->SetDefaultDockId(m_CodeEditorDockId);
            m_CodeEditorPanel->SetPanelDockId(m_CodeEditorDockId);
            m_CodeEditorPanel->SetOpen(true);
            m_CodeEditorPanel->RequestPanelRedock();
        }
        return *m_CodeEditorPanel;
    }

    bool Editor::OpenSourceFile(const std::filesystem::path& path, std::string* error)
    {
        if (error)
            error->clear();
        if (!CodeEditorPanel::IsSupportedSourcePath(path))
        {
            if (error)
                *error = "Only C/C++ source files can be opened in the code editor.";
            return false;
        }
        const bool created = !m_CodeEditorPanel;
        if (!GetOrCreateCodeEditorPanel().OpenSource(path, error))
        {
            if (created)
                m_CodeEditorPanel.reset();
            return false;
        }
        return true;
    }

    bool Editor::OpenSourceAtLocation(
        const std::filesystem::path& path,
        int line,
        int column,
        std::string* error)
    {
        if (error)
            error->clear();
        if (!CodeEditorPanel::IsSupportedSourcePath(path))
        {
            if (error)
                *error = "Only C/C++ source files can be opened in the code editor.";
            return false;
        }
        const bool created = !m_CodeEditorPanel;
        if (!GetOrCreateCodeEditorPanel().OpenAtLocation(path, line, column, error))
        {
            if (created)
                m_CodeEditorPanel.reset();
            return false;
        }
        return true;
    }

    void Editor::PollEditorPanelLifecycle() noexcept
    {
        if (m_CodeEditorPanel && !m_CodeEditorPanel->IsOpen() &&
            m_CodeEditorPanel->GetOpenDocumentCount() == 0)
        {
            m_CodeEditorPanel.reset();
        }
    }

    EditorPanel* Editor::FindPanel(std::string_view panelName) noexcept
    {
        if (m_GamePanel && panelName == m_GamePanel->GetName())
            return m_GamePanel.get();
        if (m_CodeEditorPanel && panelName == m_CodeEditorPanel->GetName())
            return m_CodeEditorPanel.get();
        for (EditorPanel* panel : m_Panels)
        {
            if (panelName == panel->GetName())
                return panel;
        }
        return nullptr;
    }

    const EditorPanel* Editor::FindPanel(std::string_view panelName) const noexcept
    {
        if (m_GamePanel && panelName == m_GamePanel->GetName())
            return m_GamePanel.get();
        if (m_CodeEditorPanel && panelName == m_CodeEditorPanel->GetName())
            return m_CodeEditorPanel.get();
        for (const EditorPanel* panel : m_Panels)
        {
            if (panelName == panel->GetName())
                return panel;
        }
        return nullptr;
    }

    bool Editor::SetPanelVisible(std::string_view panelName, bool visible) noexcept
    {
        for (EditorPanel* panel : m_Panels)
        {
            if (panelName == panel->GetName())
            {
                const bool wasOpen = panel->IsOpen();
                panel->SetOpen(visible);
                if (visible && !wasOpen)
                    panel->RequestPanelRedock();
                return true;
            }
        }
        if (panelName == "Game")
        {
            if (!m_GamePanel)
            {
                if (!visible)
                    return true;
                (void)EnsureGamePanel();
                return true;
            }
            const bool wasOpen = m_GamePanel->IsOpen();
            m_GamePanel->SetOpen(visible);
            if (visible && !wasOpen)
                m_GamePanel->RequestPanelRedock();
            return true;
        }
        if (panelName == "C++ Editor")
        {
            if (!m_CodeEditorPanel)
            {
                if (!visible)
                    return true;
                (void)GetOrCreateCodeEditorPanel();
                return true;
            }
            const bool wasOpen = m_CodeEditorPanel->IsOpen();
            m_CodeEditorPanel->SetOpen(visible);
            if (visible && !wasOpen)
                m_CodeEditorPanel->RequestPanelRedock();
            if (!visible)
                PollEditorPanelLifecycle();
            return true;
        }
        return false;
    }

    bool Editor::IsPanelVisible(std::string_view panelName) const noexcept
    {
        const EditorPanel* panel = FindPanel(panelName);
        return panel && panel->IsOpen();
    }

    void Editor::ResetLayout() noexcept
    {
        m_ResetLayoutRequested = true;
        // Restore the default workspace panels so closing every panel cannot strand the user.
        // Opt-in and on-demand panels (Asset Tree, Project Settings, Game, C++ Editor) keep their state.
        const auto restore = [](EditorPanel& panel) {
            if (!panel.IsOpen())
                panel.RequestPanelRedock();
            panel.SetOpen(true);
        };
        for (EditorPanel* panel : m_Panels)
        {
            if (panel == &m_AssetTreePanel || panel == &m_ProjectSettingsPanel)
                continue;
            if (panel == &m_AudioMixerPanel)
                continue;
            if (panel == &m_ParticlePreviewPanel)
                continue;
            if (panel == &m_NavigationPanel || panel == &m_TerrainPanel)
                continue;
            restore(*panel);
        }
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

        // Right column: Hierarchy (top) over Inspector (bottom) at an even split.
        ImGuiID right = 0;
        ImGuiID center = 0;
        ImGui::DockBuilderSplitNode(dockspaceId, ImGuiDir_Right, 0.18f, &right, &center);
        ImGuiID rightBottom = 0;
        ImGuiID rightTop = 0;
        ImGui::DockBuilderSplitNode(right, ImGuiDir_Down, 0.50f, &rightBottom, &rightTop);
        // Centre: Viewport occupies the top; Asset Browser and Console share the bottom tabs.
        ImGuiID centerBottom = 0;
        ImGuiID centerTop = 0;
        ImGui::DockBuilderSplitNode(center, ImGuiDir_Down, 0.28f, &centerBottom, &centerTop);

        ImGui::DockBuilderDockWindow("Hierarchy", rightTop);
        ImGui::DockBuilderDockWindow("Asset Tree", rightTop);
        ImGui::DockBuilderDockWindow("Inspector", rightBottom);
        ImGui::DockBuilderDockWindow("Project Settings", rightBottom);
        ImGui::DockBuilderDockWindow("Viewport", centerTop);
        ImGui::DockBuilderDockWindow("Game", centerTop);
        ImGui::DockBuilderDockWindow("Particle Preview", centerTop);
        ImGui::DockBuilderDockWindow("Navigation", centerTop);
        ImGui::DockBuilderDockWindow("Terrain", centerTop);
        ImGui::DockBuilderDockWindow("Console", centerBottom);
        ImGui::DockBuilderDockWindow("Audio Mixer", centerBottom);
        ImGui::DockBuilderDockWindow("Asset Browser", centerBottom);
        ImGui::DockBuilderDockWindow("C++ Editor", centerBottom);
        // Keep Console as the selected default tab, with Asset Browser available beside it.
        if (ImGuiWindowSettings* consoleSettings = ImGui::FindWindowSettingsByID(ImHashStr("Console")))
            consoleSettings->DockOrder = 1;
        if (ImGuiWindowSettings* browserSettings = ImGui::FindWindowSettingsByID(ImHashStr("Asset Browser")))
            browserSettings->DockOrder = 0;
        m_CodeEditorDockId = static_cast<unsigned int>(centerBottom);
        m_GameDockId = static_cast<unsigned int>(centerTop);
        m_ViewportPanel.SetPanelDockId(m_GameDockId);
        m_SceneHierarchyPanel.SetPanelDockId(static_cast<unsigned int>(rightTop));
        m_AssetTreePanel.SetPanelDockId(static_cast<unsigned int>(rightTop));
        m_InspectorPanel.SetPanelDockId(static_cast<unsigned int>(rightBottom));
        m_ProjectSettingsPanel.SetPanelDockId(static_cast<unsigned int>(rightBottom));
        m_ConsolePanel.SetPanelDockId(m_CodeEditorDockId);
        m_AudioMixerPanel.SetPanelDockId(m_CodeEditorDockId);
        m_ParticlePreviewPanel.SetPanelDockId(m_GameDockId);
        m_AssetsBrowserPanel.SetPanelDockId(m_CodeEditorDockId);
        if (m_GamePanel)
            m_GamePanel->SetPanelDockId(m_GameDockId);
        if (m_CodeEditorPanel)
        {
            m_CodeEditorPanel->SetDefaultDockId(m_CodeEditorDockId);
            m_CodeEditorPanel->SetPanelDockId(m_CodeEditorDockId);
            if (reset)
                m_CodeEditorPanel->QueueDocumentRedock();
        }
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
        ImGui::Begin("Mofai Editor Dockspace", nullptr, flags);
        ImGui::PopStyleVar(2);

        if (ImGui::BeginMenuBar())
        {
            if (ImGui::BeginMenu("Project"))
            {
                if (ImGui::MenuItem("New Project..."))
                {
                    ProjectHub& hub = GetOrCreateProjectHub();
                    hub.ShowCreateTab();
                    hub.SetVisible(true);
                }
                if (ImGui::MenuItem("Open Project..."))
                {
                    ProjectHub& hub = GetOrCreateProjectHub();
                    hub.ShowOpenTab();
                    hub.SetVisible(true);
                }
                if (ImGui::MenuItem("Import Folder..."))
                {
                    ProjectHub& hub = GetOrCreateProjectHub();
                    hub.ShowImportTab();
                    hub.SetVisible(true);
                }
                ImGui::Separator();
                if (ImGui::MenuItem("Switch Project..."))
                    ShowProjectHub(true);
                if (ImGui::MenuItem("Close Project", nullptr, false,
                        HasActiveProject() || IsTransientProjectRoot()))
                {
                    CloseProject();
                }
                ImGui::EndMenu();
            }
            if (ImGui::BeginMenu("Scene"))
            {
                if (ImGui::MenuItem("Save Scene", "Ctrl+S", false,
                        m_PlayState == PlayState::Editing && HasActiveProject()))
                {
                    std::string error;
                    if (!SaveScene(&error)) AddConsoleMessage("Save scene failed: " + error);
                }
                if (ImGui::MenuItem("Create Entity...", nullptr, false,
                        m_PlayState == PlayState::Editing && m_ActiveScene))
                {
                    m_ObjectCreationWindow.Open();
                }
                if (ImGui::MenuItem("Create Empty Entity", nullptr, false,
                        m_PlayState == PlayState::Editing && m_ActiveScene))
                {
                    std::string error;
                    if (!CreateEmptyEntity(&error))
                        AddConsoleMessage("Create entity failed: " + error);
                }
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
                for (const char* panelName : PanelNames)
                {
                    EditorPanel* panel = FindPanel(panelName);
                    // On-demand panels (Game, C++ Editor) are created when enabled from this menu.
                    bool visible = panel && panel->IsOpen();
                    if (ImGui::MenuItem(panelName, nullptr, &visible))
                        (void)SetPanelVisible(panelName, visible);
                }
                ImGui::Separator();
                if (ImGui::MenuItem("Reset Layout"))
                    ResetLayout();
                ImGui::EndMenu();
            }
            ImGui::Separator();
            if (ImGui::MenuItem(m_PlayState == PlayState::Paused ? "Resume" : "Play", nullptr, false,
                    m_PlayState != PlayState::Playing && m_ActiveRenderer && GetAssetRegistry()))
            {
                std::string error;
                if (!StartPlay(&error)) AddConsoleMessage("Play failed: " + error);
            }
            if (ImGui::MenuItem("Pause", nullptr, false, m_PlayState == PlayState::Playing)) PausePlay();
            if (ImGui::MenuItem("Stop", nullptr, false, m_PlayState != PlayState::Editing)) StopPlay();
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
