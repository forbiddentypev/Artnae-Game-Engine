#include "ProjectHub.h"
#include "Editor.h"

#include <imgui.h>
#include <SDL3/SDL.h>

#include <algorithm>
#include <cstring>
#include <mutex>
#include <utility>

namespace Mofai::Editor
{
    struct ProjectHub::DialogState
    {
        std::mutex Mutex;
        DialogKind Kind = DialogKind::CreateLocation;
        bool Completed = false;
        bool Cancelled = false;
        std::string Path;
        std::string Error;
    };

    namespace
    {
        void CopyToBuffer(char* buffer, std::size_t bufferSize, std::string_view value)
        {
            if (!buffer || bufferSize == 0)
                return;
            const std::size_t length = std::min(value.size(), bufferSize - 1);
            std::copy_n(value.data(), length, buffer);
            buffer[length] = '\0';
        }

        std::string DeriveProjectFilePreview(std::string_view name)
        {
            if (name.empty())
                return {};
            return ProjectFile::DeriveProjectFileName(name).generic_string();
        }

        std::string TextFromBuffer(const char* buffer)
        {
            const std::string text = buffer ? buffer : "";
            const auto first = text.find_first_not_of(" \t\r\n");
            if (first == std::string::npos)
                return {};
            const auto last = text.find_last_not_of(" \t\r\n");
            return text.substr(first, last - first + 1);
        }

        std::filesystem::path PathFromBuffer(const char* buffer)
        {
            const std::string text = TextFromBuffer(buffer);
            return text.empty() ? std::filesystem::path{} : std::filesystem::path{text};
        }
    }

    ProjectHub::ProjectHub() = default;

    ProjectHub::~ProjectHub() = default;

    void ProjectHub::SetActiveTab(ProjectHubTab tab) noexcept
    {
        m_ActiveTab = tab;
        m_RequestTabSelection = true;
    }

    void ProjectHub::SetCreateName(std::string_view name)
    {
        CopyToBuffer(m_CreateName, sizeof(m_CreateName), name);
        m_CreateError.clear();
    }

    void ProjectHub::SetCreateLocation(const std::filesystem::path& location)
    {
        CopyToBuffer(m_CreateLocation, sizeof(m_CreateLocation), location.string());
        m_CreateError.clear();
    }

    void ProjectHub::SetCreateOptions(const ProjectCreationOptions& options)
    {
        CopyToBuffer(m_CreateMaterials, sizeof(m_CreateMaterials), options.MaterialsDirectory.generic_string());
        CopyToBuffer(m_CreateShaders, sizeof(m_CreateShaders), options.ShadersDirectory.generic_string());
        CopyToBuffer(m_CreateTextures, sizeof(m_CreateTextures), options.TexturesDirectory.generic_string());
        CopyToBuffer(m_CreateModels, sizeof(m_CreateModels), options.ModelsDirectory.generic_string());
        CopyToBuffer(m_CreateScenes, sizeof(m_CreateScenes), options.ScenesDirectory.generic_string());
        CopyToBuffer(m_CreateScripts, sizeof(m_CreateScripts), options.ScriptsDirectory.generic_string());
        CopyToBuffer(m_CreateTerrain, sizeof(m_CreateTerrain), options.TerrainDirectory.generic_string());
        CopyToBuffer(m_CreateBuild, sizeof(m_CreateBuild), options.BuildDirectory.generic_string());
        CopyToBuffer(m_CreateCMakeRoot, sizeof(m_CreateCMakeRoot), options.CMakeRoot.generic_string());
        CopyToBuffer(m_CreateBuildConfiguration, sizeof(m_CreateBuildConfiguration),
            options.BuildConfiguration);
        m_CreateGenerateCpp = options.GenerateCppCMakeProject;
        m_CreateError.clear();
    }

    ProjectCreationOptions ProjectHub::GetCreateOptions() const
    {
        ProjectCreationOptions options;
        options.MaterialsDirectory = PathFromBuffer(m_CreateMaterials);
        options.ShadersDirectory = PathFromBuffer(m_CreateShaders);
        options.TexturesDirectory = PathFromBuffer(m_CreateTextures);
        options.ModelsDirectory = PathFromBuffer(m_CreateModels);
        options.ScenesDirectory = PathFromBuffer(m_CreateScenes);
        options.ScriptsDirectory = PathFromBuffer(m_CreateScripts);
        options.TerrainDirectory = PathFromBuffer(m_CreateTerrain);
        options.BuildDirectory = PathFromBuffer(m_CreateBuild);
        options.CMakeRoot = PathFromBuffer(m_CreateCMakeRoot);
        options.BuildConfiguration = TextFromBuffer(m_CreateBuildConfiguration);
        options.GenerateCppCMakeProject = m_CreateGenerateCpp;
        return options;
    }

    void ProjectHub::SetCreateCMakeRoot(const std::filesystem::path& cmakeRoot)
    {
        CopyToBuffer(m_CreateCMakeRoot, sizeof(m_CreateCMakeRoot), cmakeRoot.generic_string());
        m_CreateError.clear();
    }

    std::filesystem::path ProjectHub::GetCreateCMakeRoot() const
    {
        return PathFromBuffer(m_CreateCMakeRoot);
    }

    void ProjectHub::SetCreateBuildConfiguration(std::string_view configuration)
    {
        CopyToBuffer(m_CreateBuildConfiguration, sizeof(m_CreateBuildConfiguration), configuration);
        m_CreateError.clear();
    }

    std::string ProjectHub::GetCreateBuildConfiguration() const
    {
        return TextFromBuffer(m_CreateBuildConfiguration);
    }

    void ProjectHub::SetOpenProjectPath(const std::filesystem::path& projectPath)
    {
        CopyToBuffer(m_OpenProjectFile, sizeof(m_OpenProjectFile), projectPath.string());
        m_OpenError.clear();
    }

    void ProjectHub::SetOpenCMakeRoot(const std::filesystem::path& cmakeRoot)
    {
        CopyToBuffer(m_OpenCMakeRoot, sizeof(m_OpenCMakeRoot), cmakeRoot.generic_string());
        m_OpenError.clear();
    }

    std::filesystem::path ProjectHub::GetOpenCMakeRoot() const
    {
        return PathFromBuffer(m_OpenCMakeRoot);
    }

    void ProjectHub::SetImportFolder(const std::filesystem::path& folder)
    {
        CopyToBuffer(m_ImportFolder, sizeof(m_ImportFolder), folder.string());
        m_ImportError.clear();
    }

    void ProjectHub::SetImportName(std::string_view name)
    {
        CopyToBuffer(m_ImportName, sizeof(m_ImportName), name);
        m_ImportError.clear();
    }

    void ProjectHub::SetImportCMakeRoot(const std::filesystem::path& cmakeRoot)
    {
        CopyToBuffer(m_ImportCMakeRoot, sizeof(m_ImportCMakeRoot), cmakeRoot.generic_string());
        m_ImportError.clear();
    }

    std::filesystem::path ProjectHub::GetImportCMakeRoot() const
    {
        return PathFromBuffer(m_ImportCMakeRoot);
    }

    bool ProjectHub::SubmitCreate(Editor& editor, std::string* error)
    {
        std::string message;
        if (!editor.CreateProject(std::filesystem::path{m_CreateLocation}, m_CreateName,
                GetCreateOptions(), &message))
        {
            m_CreateError = message;
            m_Visible = true;
            if (error)
                *error = std::move(message);
            return false;
        }
        m_CreateError.clear();
        m_Visible = false;
        if (error)
            error->clear();
        return true;
    }

    bool ProjectHub::SubmitOpen(Editor& editor, std::string* error)
    {
        std::string message;
        if (!editor.OpenProject(std::filesystem::path{m_OpenProjectFile}, GetOpenCMakeRoot(), &message))
        {
            m_OpenError = message;
            m_Visible = true;
            if (error)
                *error = std::move(message);
            return false;
        }
        m_OpenError.clear();
        m_Visible = false;
        if (error)
            error->clear();
        return true;
    }

    bool ProjectHub::SubmitImport(Editor& editor, std::string* error)
    {
        std::string message;
        if (!editor.ImportFolder(std::filesystem::path{m_ImportFolder}, m_ImportName,
                GetImportCMakeRoot(), &message))
        {
            m_ImportError = message;
            m_Visible = true;
            if (error)
                *error = std::move(message);
            return false;
        }
        m_ImportError.clear();
        m_Visible = false;
        if (error)
            error->clear();
        return true;
    }

    bool ProjectHub::CanUseNativeDialogs() const noexcept
    {
        if (!m_NativeWindowHandle)
            return false;
        const char* driver = SDL_GetCurrentVideoDriver();
        if (!driver)
            return false;
        return std::strcmp(driver, "offscreen") != 0 && std::strcmp(driver, "dummy") != 0;
    }

    void ProjectHub::RequestFolderDialog(DialogKind kind, const char* defaultLocation)
    {
        if (m_PendingDialog)
            return;
        if (!CanUseNativeDialogs())
        {
            const std::string message =
                "Native folder dialog is unavailable; enter the folder path manually.";
            if (kind == DialogKind::CreateLocation)
                m_CreateError = message;
            else
                m_ImportError = message;
            return;
        }

        auto state = std::make_shared<DialogState>();
        state->Kind = kind;
        m_PendingDialog = state;
        auto* holder = new std::shared_ptr<DialogState>(state);
        SDL_ShowOpenFolderDialog(
            [](void* userdata, const char* const* filelist, int) {
                std::unique_ptr<std::shared_ptr<DialogState>> holder(
                    static_cast<std::shared_ptr<DialogState>*>(userdata));
                std::shared_ptr<DialogState> state = *holder;
                std::lock_guard<std::mutex> lock(state->Mutex);
                if (!filelist)
                {
                    state->Error = SDL_GetError();
                }
                else if (!filelist[0])
                {
                    state->Cancelled = true;
                }
                else
                {
                    state->Path = filelist[0];
                }
                state->Completed = true;
            },
            holder,
            static_cast<SDL_Window*>(m_NativeWindowHandle),
            defaultLocation && *defaultLocation ? defaultLocation : nullptr,
            false);
    }

    void ProjectHub::RequestFileDialog(
        DialogKind kind,
        const char* defaultLocation,
        bool cmakeRootSelection)
    {
        if (m_PendingDialog)
            return;
        if (!CanUseNativeDialogs())
        {
            const std::string message = cmakeRootSelection
                ? "Native file dialog is unavailable; enter the CMakeLists.txt path manually."
                : "Native file dialog is unavailable; enter the .mofai path manually.";
            if (kind == DialogKind::OpenProjectFile || kind == DialogKind::OpenCMakeRoot)
                m_OpenError = message;
            else if (kind == DialogKind::ImportCMakeRoot)
                m_ImportError = message;
            else
                m_CreateError = message;
            return;
        }

        static const SDL_DialogFileFilter projectFilters[] = {
            {"Mofai Project", "mofai;art"},
            {"All Files", "*"}
        };
        static const SDL_DialogFileFilter cmakeFilters[] = {
            {"CMakeLists.txt", "txt"},
            {"All Files", "*"}
        };
        auto state = std::make_shared<DialogState>();
        state->Kind = kind;
        m_PendingDialog = state;
        auto* holder = new std::shared_ptr<DialogState>(state);
        SDL_ShowOpenFileDialog(
            [](void* userdata, const char* const* filelist, int) {
                std::unique_ptr<std::shared_ptr<DialogState>> holder(
                    static_cast<std::shared_ptr<DialogState>*>(userdata));
                std::shared_ptr<DialogState> state = *holder;
                std::lock_guard<std::mutex> lock(state->Mutex);
                if (!filelist)
                {
                    state->Error = SDL_GetError();
                }
                else if (!filelist[0])
                {
                    state->Cancelled = true;
                }
                else
                {
                    state->Path = filelist[0];
                }
                state->Completed = true;
            },
            holder,
            static_cast<SDL_Window*>(m_NativeWindowHandle),
            cmakeRootSelection ? cmakeFilters : projectFilters,
            2,
            defaultLocation && *defaultLocation ? defaultLocation : nullptr,
            false);
    }

    void ProjectHub::PollNativeDialog()
    {
        if (!m_PendingDialog)
            return;

        bool completed = false;
        bool cancelled = false;
        std::string path;
        std::string error;
        DialogKind kind = DialogKind::CreateLocation;
        {
            std::lock_guard<std::mutex> lock(m_PendingDialog->Mutex);
            if (!m_PendingDialog->Completed)
                return;
            completed = true;
            cancelled = m_PendingDialog->Cancelled;
            path = m_PendingDialog->Path;
            error = m_PendingDialog->Error;
            kind = m_PendingDialog->Kind;
        }
        m_PendingDialog.reset();
        if (!completed)
            return;
        ApplyDialogResult(kind, cancelled, path, error);
    }

    void ProjectHub::ApplyDialogResult(
        DialogKind kind,
        bool cancelled,
        const std::string& path,
        const std::string& error)
    {
        if (!error.empty())
        {
            const std::string message = "Dialog failed: " + error;
            if (kind == DialogKind::CreateLocation || kind == DialogKind::CreateCMakeRoot)
                m_CreateError = message;
            else if (kind == DialogKind::OpenProjectFile || kind == DialogKind::OpenCMakeRoot)
                m_OpenError = message;
            else
                m_ImportError = message;
            return;
        }
        if (cancelled || path.empty())
            return;
        switch (kind)
        {
            case DialogKind::CreateLocation:
                CopyToBuffer(m_CreateLocation, sizeof(m_CreateLocation), path);
                m_CreateError.clear();
                break;
            case DialogKind::OpenProjectFile:
                CopyToBuffer(m_OpenProjectFile, sizeof(m_OpenProjectFile), path);
                m_OpenError.clear();
                break;
            case DialogKind::ImportFolder:
                CopyToBuffer(m_ImportFolder, sizeof(m_ImportFolder), path);
                m_ImportError.clear();
                break;
            case DialogKind::CreateCMakeRoot:
                CopyToBuffer(m_CreateCMakeRoot, sizeof(m_CreateCMakeRoot), path);
                m_CreateError.clear();
                break;
            case DialogKind::OpenCMakeRoot:
                CopyToBuffer(m_OpenCMakeRoot, sizeof(m_OpenCMakeRoot), path);
                m_OpenError.clear();
                break;
            case DialogKind::ImportCMakeRoot:
                CopyToBuffer(m_ImportCMakeRoot, sizeof(m_ImportCMakeRoot), path);
                m_ImportError.clear();
                break;
        }
    }

    void ProjectHub::RenderCreateTab(Editor& editor)
    {
        ImGui::TextWrapped("Create a new project in an existing empty folder. Spaces in the name become '-' in the .mofai file name.");
        ImGui::Spacing();
        ImGui::TextUnformatted("Project Name");
        if (ImGui::InputTextWithHint("##CreateName", "Infernal Halo", m_CreateName, sizeof(m_CreateName)))
            m_CreateError.clear();
        ImGui::TextUnformatted("Location");
        if (ImGui::InputTextWithHint("##CreateLocation", "/path/to/empty/folder", m_CreateLocation, sizeof(m_CreateLocation)))
            m_CreateError.clear();
        ImGui::SameLine();
        ImGui::BeginDisabled(IsNativeDialogPending());
        if (ImGui::Button("Browse##CreateLocation"))
            RequestFolderDialog(DialogKind::CreateLocation, m_CreateLocation);
        ImGui::EndDisabled();
        const std::string preview = DeriveProjectFilePreview(m_CreateName);
        if (!preview.empty())
            ImGui::TextDisabled("Project file: %s", preview.c_str());
        if (ImGui::CollapsingHeader("Resource Locations (optional)"))
        {
            ImGui::TextDisabled("Leave empty to detect existing folders or use defaults when assets are created.");
            ImGui::TextDisabled("No resource folders are created unless assets or the C++ template need them.");
            ImGui::InputTextWithHint("Materials", "materials", m_CreateMaterials, sizeof(m_CreateMaterials));
            ImGui::InputTextWithHint("Shaders", "shaders", m_CreateShaders, sizeof(m_CreateShaders));
            ImGui::InputTextWithHint("Textures", "textures", m_CreateTextures, sizeof(m_CreateTextures));
            ImGui::InputTextWithHint("Models", "models", m_CreateModels, sizeof(m_CreateModels));
            ImGui::InputTextWithHint("Scenes", "scenes (empty = project root)", m_CreateScenes, sizeof(m_CreateScenes));
            ImGui::InputTextWithHint("Scripts", "src", m_CreateScripts, sizeof(m_CreateScripts));
            ImGui::InputTextWithHint("Terrain", "terrain", m_CreateTerrain, sizeof(m_CreateTerrain));
            ImGui::InputTextWithHint("Build", "build", m_CreateBuild, sizeof(m_CreateBuild));
        }
        ImGui::Spacing();
        ImGui::TextUnformatted("CMake Build (optional)");
        ImGui::TextDisabled("Select an existing CMakeLists.txt or use the generated/root CMakeLists.txt.");
        if (ImGui::InputTextWithHint("CMake Root (CMakeLists.txt)", "CMakeLists.txt (project root by default)",
                m_CreateCMakeRoot, sizeof(m_CreateCMakeRoot)))
            m_CreateError.clear();
        ImGui::SameLine();
        ImGui::BeginDisabled(IsNativeDialogPending());
        if (ImGui::Button("Browse##CreateCMakeRoot"))
            RequestFileDialog(DialogKind::CreateCMakeRoot, m_CreateCMakeRoot, true);
        ImGui::EndDisabled();
        if (ImGui::InputTextWithHint("Build Configuration", "Debug, Release, or custom (optional)",
                m_CreateBuildConfiguration, sizeof(m_CreateBuildConfiguration)))
            m_CreateError.clear();
        ImGui::Checkbox("Generate C++ CMake project", &m_CreateGenerateCpp);
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Writes CMakeLists.txt at the project root and a minimal main source in the Scripts location.");
        ImGui::Spacing();
        if (ImGui::Button("Create Project") || ImGui::IsKeyPressed(ImGuiKey_Enter))
            (void)SubmitCreate(editor);
        if (!m_CreateError.empty())
            ImGui::TextWrapped("%s", m_CreateError.c_str());
    }

    void ProjectHub::RenderOpenTab(Editor& editor)
    {
        ImGui::TextWrapped("Open an existing Mofai project (.mofai, or legacy .art). The project root is the folder containing the file.");
        ImGui::Spacing();
        ImGui::TextUnformatted("Project File");
        if (ImGui::InputTextWithHint("##OpenProjectFile", "/path/to/Project.mofai", m_OpenProjectFile, sizeof(m_OpenProjectFile)))
            m_OpenError.clear();
        ImGui::SameLine();
        ImGui::BeginDisabled(IsNativeDialogPending());
        if (ImGui::Button("Browse##OpenProjectFile"))
            RequestFileDialog(DialogKind::OpenProjectFile, m_OpenProjectFile);
        ImGui::EndDisabled();
        ImGui::TextUnformatted("CMake Root (optional)");
        ImGui::TextDisabled("Leave empty to keep the project's configured CMake root or its root CMakeLists.txt.");
        if (ImGui::InputTextWithHint("##OpenCMakeRoot", "/path/to/CMakeLists.txt", m_OpenCMakeRoot, sizeof(m_OpenCMakeRoot)))
            m_OpenError.clear();
        ImGui::SameLine();
        ImGui::BeginDisabled(IsNativeDialogPending());
        if (ImGui::Button("Browse##OpenCMakeRoot"))
            RequestFileDialog(DialogKind::OpenCMakeRoot, m_OpenCMakeRoot, true);
        ImGui::EndDisabled();
        ImGui::Spacing();
        if (ImGui::Button("Open Project") || ImGui::IsKeyPressed(ImGuiKey_Enter))
            (void)SubmitOpen(editor);
        if (!m_OpenError.empty())
            ImGui::TextWrapped("%s", m_OpenError.c_str());
    }

    void ProjectHub::RenderImportTab(Editor& editor)
    {
        ImGui::TextWrapped("Import an existing folder without moving, overwriting, or deleting its files. Only the .mofai project file and .mofai folder are added.");
        ImGui::Spacing();
        ImGui::TextUnformatted("Folder");
        if (ImGui::InputTextWithHint("##ImportFolder", "/path/to/existing/folder", m_ImportFolder, sizeof(m_ImportFolder)))
            m_ImportError.clear();
        ImGui::SameLine();
        ImGui::BeginDisabled(IsNativeDialogPending());
        if (ImGui::Button("Browse##ImportFolder"))
            RequestFolderDialog(DialogKind::ImportFolder, m_ImportFolder);
        ImGui::EndDisabled();
        ImGui::TextUnformatted("Project Name (optional)");
        if (ImGui::InputTextWithHint("##ImportName", "Leave empty to derive from folder name", m_ImportName, sizeof(m_ImportName)))
            m_ImportError.clear();
        ImGui::TextUnformatted("CMake Root (optional)");
        ImGui::TextDisabled("Select an existing CMakeLists.txt for building this folder.");
        if (ImGui::InputTextWithHint("##ImportCMakeRoot", "/path/to/CMakeLists.txt", m_ImportCMakeRoot, sizeof(m_ImportCMakeRoot)))
            m_ImportError.clear();
        ImGui::SameLine();
        ImGui::BeginDisabled(IsNativeDialogPending());
        if (ImGui::Button("Browse##ImportCMakeRoot"))
            RequestFileDialog(DialogKind::ImportCMakeRoot, m_ImportCMakeRoot, true);
        ImGui::EndDisabled();
        ImGui::Spacing();
        if (ImGui::Button("Import Folder") || ImGui::IsKeyPressed(ImGuiKey_Enter))
            (void)SubmitImport(editor);
        if (!m_ImportError.empty())
            ImGui::TextWrapped("%s", m_ImportError.c_str());
    }

    void ProjectHub::Render(Editor& editor)
    {
        PollNativeDialog();
        if (!m_Visible)
            return;

        bool open = m_Visible;
        ImGui::SetNextWindowSize(ImVec2(600.0f, 380.0f), ImGuiCond_FirstUseEver);
        if (!ImGui::Begin("Project Hub", &open))
        {
            ImGui::End();
            m_Visible = open;
            return;
        }
        if (!open)
            m_Visible = false;

        ImGui::TextWrapped("Create a project, open an existing Mofai project, or import an existing folder.");
        if (IsNativeDialogPending())
            ImGui::TextDisabled("Waiting for native dialog...");
        ImGui::Separator();

        if (ImGui::BeginTabBar("##ProjectHubTabs"))
        {
            if (ImGui::BeginTabItem("Create",
                    nullptr,
                    m_RequestTabSelection && m_ActiveTab == ProjectHubTab::Create
                        ? ImGuiTabItemFlags_SetSelected
                        : ImGuiTabItemFlags_None))
            {
                m_ActiveTab = ProjectHubTab::Create;
                RenderCreateTab(editor);
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Open",
                    nullptr,
                    m_RequestTabSelection && m_ActiveTab == ProjectHubTab::Open
                        ? ImGuiTabItemFlags_SetSelected
                        : ImGuiTabItemFlags_None))
            {
                m_ActiveTab = ProjectHubTab::Open;
                RenderOpenTab(editor);
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Import",
                    nullptr,
                    m_RequestTabSelection && m_ActiveTab == ProjectHubTab::Import
                        ? ImGuiTabItemFlags_SetSelected
                        : ImGuiTabItemFlags_None))
            {
                m_ActiveTab = ProjectHubTab::Import;
                RenderImportTab(editor);
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
            m_RequestTabSelection = false;
        }
        ImGui::End();
    }
}
