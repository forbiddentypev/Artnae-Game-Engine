#include <Assets/Assets.h>
#include <Editor/Editor.h>
#include <Editor/MaterialAuthoring.h>
#include <Editor/PrimitiveAssets.h>
#include <Editor/ProjectFolderBrowser.h>
#include <Editor/ProjectHub.h>
#include <Editor/SceneSaveDialog.h>
#include <Editor/ShaderAuthoring.h>
#include <Project/Project.h>
#include <Project/ProjectLayout.h>
#include <Project/ProjectManager.h>
#include <Resources/Resources.h>
#include <Scene/Scene.h>

#include <catch2/catch_test_macros.hpp>

#include <Scripting/ScriptEngine.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

namespace
{
    struct EditorWorkflowTempDir
    {
        explicit EditorWorkflowTempDir(const char* name)
            : Path(std::filesystem::temp_directory_path() /
                (std::string{"mofai_project_workflow_editor_"} + name))
        {
            std::error_code error;
            std::filesystem::remove_all(Path, error);
            std::filesystem::create_directories(Path, error);
        }

        ~EditorWorkflowTempDir()
        {
            std::error_code error;
            std::filesystem::remove_all(Path, error);
        }

        std::filesystem::path Path;
    };

    void WriteEditorFixture(const std::filesystem::path& path, std::string_view text)
    {
        if (!path.parent_path().empty())
            std::filesystem::create_directories(path.parent_path());
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        output.write(text.data(), static_cast<std::streamsize>(text.size()));
    }

    std::string ReadEditorFixture(const std::filesystem::path& path)
    {
        std::ifstream input(path, std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    }
}

TEST_CASE("Project folder browser and scene save dialog navigate and validate destinations")
{
    EditorWorkflowTempDir root{"folder_browser"};
    std::filesystem::create_directories(root.Path / "Levels/Act1");
    std::filesystem::create_directories(root.Path / ".mofai");
    std::filesystem::create_directories(root.Path / "Content");
    WriteEditorFixture(root.Path / "Levels/readme.txt", "data");

    Mofai::Editor::ProjectFolderBrowser browser;
    std::string error;
    REQUIRE(browser.SetRootAndFolder(root.Path, "", &error));
    REQUIRE(error.empty());
    REQUIRE(browser.GetCurrentFolder().empty());
    REQUIRE(browser.GetChildFolders() ==
        std::vector<std::filesystem::path>{"Content", "Levels"});
    REQUIRE(browser.NavigateInto("Levels", &error));
    REQUIRE(browser.GetCurrentFolder() == "Levels");
    REQUIRE(browser.GetBreadcrumbs() == std::vector<std::filesystem::path>{"Levels"});
    REQUIRE(browser.CreateFolder("New Area", &error));
    REQUIRE(std::filesystem::is_directory(root.Path / "Levels/New Area"));
    REQUIRE(browser.CreateFolder("New Area", &error));
    REQUIRE_FALSE(browser.CreateFolder("Bad/Name", &error));
    REQUIRE_FALSE(browser.CreateFolder("..", &error));
    REQUIRE_FALSE(browser.NavigateInto("..", &error));
    REQUIRE(browser.NavigateInto("New Area", &error));
    REQUIRE(browser.GetCurrentFolder() == "Levels/New Area");
    REQUIRE(browser.NavigateUp(&error));
    REQUIRE(browser.GetCurrentFolder() == "Levels");
    REQUIRE_FALSE(browser.SetCurrentFolder("../outside", &error));
    REQUIRE_FALSE(browser.SetCurrentFolder(root.Path.parent_path(), &error));

    Mofai::Editor::SceneSaveDialog dialog;
    REQUIRE(dialog.Open(root.Path, "", "Untitled.scene", &error));
    REQUIRE(dialog.IsOpen());
    REQUIRE(dialog.GetBrowser().GetCurrentFolder().empty());
    REQUIRE(dialog.GetBrowser().NavigateInto("Levels", &error));
    REQUIRE(dialog.GetBrowser().NavigateInto("New Area", &error));
    dialog.SetFilename("Intro");
    std::filesystem::path relative;
    REQUIRE(dialog.BuildDestination(relative, &error));
    REQUIRE(relative == "Levels/New Area/Intro.scene");
    dialog.SetFilename("Bad/Name.scene");
    REQUIRE_FALSE(dialog.BuildDestination(relative, &error));
    REQUIRE_FALSE(error.empty());

    REQUIRE(Mofai::Editor::NormalizeSceneDestination(
        root.Path, "Levels/Act1/Final", relative, &error));
    REQUIRE(relative == "Levels/Act1/Final.scene");
    REQUIRE(Mofai::Editor::NormalizeSceneDestination(
        root.Path, root.Path / "Content/Absolute.scene", relative, &error));
    REQUIRE(relative == "Content/Absolute.scene");
    REQUIRE_FALSE(Mofai::Editor::NormalizeSceneDestination(
        root.Path, "../Outside.scene", relative, &error));
    REQUIRE_FALSE(Mofai::Editor::NormalizeSceneDestination(
        root.Path, root.Path.parent_path() / "Outside.scene", relative, &error));
    REQUIRE_FALSE(Mofai::Editor::NormalizeSceneDestination(
        root.Path, "Content/Wrong.txt", relative, &error));
    dialog.Close();
    REQUIRE_FALSE(dialog.IsOpen());
}

TEST_CASE("Editor saves scenes to explicit custom project locations and restores them on reopen")
{
    EditorWorkflowTempDir root{"editor_scene_save"};
    Mofai::Scene scene;
    Mofai::Editor::Editor editor;
    editor.SetActiveScene(&scene);

    Mofai::ProjectCreationOptions options;
    options.ScenesDirectory = "story/levels";
    options.MaterialsDirectory = "content/materials";
    options.ShadersDirectory = "content/shaders";
    std::string error;
    REQUIRE(editor.CreateProject(root.Path, "Story Project", options, &error));
    REQUIRE(error.empty());
    REQUIRE_FALSE(std::filesystem::exists(root.Path / "story"));
    REQUIRE_FALSE(std::filesystem::exists(root.Path / "assets"));
    REQUIRE_FALSE(std::filesystem::exists(root.Path / "scenes"));
    REQUIRE_FALSE(std::filesystem::exists(root.Path / "scripts"));

    REQUIRE(editor.CreateEmptyEntity(&error));
    const Mofai::Entity marker = editor.GetSelection();
    REQUIRE(marker);
    scene.SetName(marker, "Marker");

    // Untitled scenes open the dialog instead of writing a hard-coded scenes/Untitled.scene file.
    REQUIRE_FALSE(editor.SaveScene(&error));
    REQUIRE(editor.GetSceneSaveDialog().IsOpen());
    // The configured scenes folder does not exist yet, so the dialog starts at the project root.
    REQUIRE(editor.GetSceneSaveDialog().GetBrowser().GetCurrentFolder().empty());
    REQUIRE_FALSE(std::filesystem::exists(root.Path / "scenes/Untitled.scene"));
    editor.CloseSceneSaveDialog();
    error.clear();

    REQUIRE_FALSE(editor.SaveSceneAs("../Outside.scene", &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE_FALSE(std::filesystem::exists(root.Path.parent_path() / "Outside.scene"));

    REQUIRE(editor.SaveSceneAs("story/levels/Intro", &error));
    REQUIRE(error.empty());
    const auto sceneFile = root.Path / "story/levels/Intro.scene";
    REQUIRE(std::filesystem::is_regular_file(sceneFile));
    REQUIRE_FALSE(std::filesystem::exists(root.Path / "scenes"));
    REQUIRE(editor.GetActiveProject()->GetSettings().StartupScene == "story/levels/Intro.scene");

    REQUIRE(editor.GetAssetRegistry()->FindByPath("story/levels/Intro.scene") != nullptr);
    REQUIRE(editor.GetAssetRegistry()->FindByPath("story/levels/Intro.scene")->Type ==
        Mofai::AssetType::Scene);

    // Subsequent Save Scene uses the selected scene file directly.
    scene.SetName(marker, "Marker Renamed");
    REQUIRE(editor.SaveScene(&error));
    REQUIRE(error.empty());

    // A fresh editor restores the persisted resource locations and startup scene.
    Mofai::Scene reopenedScene;
    Mofai::Editor::Editor reopened;
    reopened.SetActiveScene(&reopenedScene);
    REQUIRE(reopened.OpenProject(editor.GetActiveProject()->GetProjectFilePath(), &error));
    REQUIRE(error.empty());
    REQUIRE(reopened.GetProjectLocations().Scenes == "story/levels");
    REQUIRE(reopened.GetProjectLocations().Materials == "content/materials");
    REQUIRE(reopenedScene.FindEntityByName("Marker Renamed").has_value());
    REQUIRE(std::filesystem::is_regular_file(sceneFile));
}

TEST_CASE("Material, shader, and primitive authoring honors configured project locations")
{
    EditorWorkflowTempDir root{"authoring_locations"};
    Mofai::ProjectSettings settings;
    settings.Id = Mofai::AssetId::Generate();
    settings.Name = "Located Assets";
    settings.MaterialsDirectory = "content/materials";
    settings.ShadersDirectory = "content/shaders";
    settings.TexturesDirectory = "content/textures";
    settings.ModelsDirectory = "content/models";
    const Mofai::ProjectResourceLocations locations =
        Mofai::ResolveProjectLocations(settings, root.Path);

    Mofai::AssetRegistry registry;
    std::string error;
    REQUIRE(registry.Initialize(root.Path, ".mofai/assets.artdb", &error));
    REQUIRE(registry.Scan(&error));

    Mofai::MaterialFileData material;
    material.Tint = {0.8f, 0.2f, 0.1f, 1.0f};
    Mofai::AssetId materialId;
    REQUIRE(Mofai::Editor::CreateMaterialAsset(
        registry, locations, "content/materials/Skin", material, materialId, &error));
    REQUIRE(error.empty());
    REQUIRE(materialId.IsValid());
    REQUIRE(std::filesystem::is_regular_file(root.Path / "content/materials/Skin.artmat"));
    REQUIRE(std::filesystem::is_regular_file(root.Path / "content/materials/DefaultLit.artmat"));
    REQUIRE(std::filesystem::is_regular_file(root.Path / "content/shaders/DefaultLit.vert"));
    REQUIRE(std::filesystem::is_regular_file(root.Path / "content/shaders/DefaultLit.frag"));
    REQUIRE_FALSE(std::filesystem::exists(root.Path / "assets"));
    REQUIRE(registry.FindByPath("content/materials/Skin.artmat") != nullptr);
    REQUIRE(registry.FindByPath("content/shaders/DefaultLit.vert") != nullptr);

    Mofai::MaterialFileData loadedMaterial;
    REQUIRE(Mofai::Editor::ReadMaterialAsset(registry, materialId, loadedMaterial, &error));
    REQUIRE(loadedMaterial.Metallic == material.Metallic);
    REQUIRE(loadedMaterial.Roughness == material.Roughness);

    Mofai::AssetId glowVertex;
    Mofai::AssetId glowFragment;
    REQUIRE(Mofai::Editor::CreateShaderPairAsset(
        registry, locations, "content/shaders/Glow", glowVertex, glowFragment, &error));
    REQUIRE(error.empty());
    REQUIRE(std::filesystem::is_regular_file(root.Path / "content/shaders/Glow.vert"));
    REQUIRE(std::filesystem::is_regular_file(root.Path / "content/shaders/Glow.frag"));
    REQUIRE(registry.Find(glowVertex) != nullptr);
    REQUIRE(registry.Find(glowVertex)->Type == Mofai::AssetType::Shader);
    REQUIRE(registry.Find(glowFragment)->Type == Mofai::AssetType::Shader);
    REQUIRE_FALSE(Mofai::Editor::CreateShaderPairAsset(
        registry, locations, "content/shaders/Glow", glowVertex, glowFragment, &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE_FALSE(Mofai::Editor::CreateShaderPairAsset(
        registry, locations, "../escape", glowVertex, glowFragment, &error));

    Mofai::Editor::PrimitiveAssetIds primitive;
    REQUIRE(Mofai::Editor::EnsurePrimitiveAssets(
        registry, Mofai::Editor::PrimitiveType::Cube, locations, primitive, &error));
    REQUIRE(error.empty());
    REQUIRE(primitive.Model.IsValid());
    REQUIRE(primitive.Material.IsValid());
    REQUIRE(std::filesystem::is_regular_file(root.Path / "content/models/primitives/Cube.obj"));
    REQUIRE_FALSE(std::filesystem::exists(root.Path / "assets/models"));
}

TEST_CASE("Project hub carries optional resource locations and C++ generation settings")
{
    Mofai::Editor::ProjectHub hub;
    Mofai::ProjectCreationOptions options;
    options.MaterialsDirectory = "content/materials";
    options.ShadersDirectory = "content/shaders";
    options.TexturesDirectory = "content/textures";
    options.ModelsDirectory = "content/models";
    options.ScenesDirectory = "story";
    options.ScriptsDirectory = "game";
    options.TerrainDirectory = "world";
    options.BuildDirectory = "out/build";
    options.GenerateCppCMakeProject = true;
    hub.SetCreateOptions(options);
    REQUIRE(hub.GetCreateOptions() == options);
    REQUIRE(hub.GetCreateOptions().GenerateCppCMakeProject);
}

namespace
{
    bool EditorConsoleContains(const Mofai::Editor::Editor& editor, std::string_view needle)
    {
        for (const std::string& message : editor.GetConsoleMessages())
        {
            if (message.find(needle) != std::string::npos)
                return true;
        }
        return false;
    }
}

TEST_CASE("Save Scene As Primary Scene choice persists and tracks primary scene renames")
{
    EditorWorkflowTempDir root{"primary_scene_save"};
    Mofai::Scene scene;
    Mofai::Editor::Editor editor;
    editor.SetActiveScene(&scene);
    std::string error;
    REQUIRE(editor.CreateProject(root.Path, "Primary Scene Project", &error));
    REQUIRE(editor.CreateEmptyEntity(&error));
    const Mofai::Entity marker = editor.GetSelection();
    REQUIRE(marker);
    scene.SetName(marker, "Initial");
    const auto projectFile = editor.GetActiveProject()->GetProjectFilePath();

    // Dialog checkbox resets to unchecked each time the dialog opens.
    editor.RequestSaveSceneDialog();
    REQUIRE(editor.GetSceneSaveDialog().IsOpen());
    REQUIRE_FALSE(editor.GetSceneSaveDialog().GetSetAsPrimary());
    editor.GetSceneSaveDialog().SetSetAsPrimary(true);
    editor.CloseSceneSaveDialog();
    editor.RequestSaveSceneDialog();
    REQUIRE_FALSE(editor.GetSceneSaveDialog().GetSetAsPrimary());
    editor.CloseSceneSaveDialog();

    // Explicit unchecked Save As does not create a Primary Scene when none is set.
    REQUIRE(editor.SaveSceneAs("levels/Main", false, &error));
    REQUIRE(error.empty());
    REQUIRE(editor.GetActiveProject()->GetSettings().StartupScene.empty());

    // Checking Set as Primary Scene registers the saved path and persists it.
    REQUIRE(editor.SaveSceneAs("levels/Main", true, &error));
    REQUIRE(error.empty());
    REQUIRE(editor.GetActiveProject()->GetSettings().StartupScene.generic_string() ==
        "levels/Main.scene");
    REQUIRE(EditorConsoleContains(editor, "Primary Scene: levels/Main.scene"));

    // Open a copied non-primary scene and save it under another name unchecked: the existing
    // Primary Scene must remain unchanged.
    REQUIRE(std::filesystem::is_regular_file(root.Path / "levels/Main.scene"));
    std::filesystem::copy_file(root.Path / "levels/Main.scene",
        root.Path / "levels/Other.scene");
    REQUIRE(editor.OpenScene(root.Path / "levels/Other.scene", &error));
    REQUIRE(error.empty());
    REQUIRE(editor.SaveSceneAs("levels/OtherRenamed", false, &error));
    REQUIRE(error.empty());
    REQUIRE(editor.GetActiveProject()->GetSettings().StartupScene.generic_string() ==
        "levels/Main.scene");

    // Checking the box switches the Primary Scene to the newly saved path.
    REQUIRE(editor.SaveSceneAs("levels/Chosen.scene", true, &error));
    REQUIRE(error.empty());
    REQUIRE(editor.GetActiveProject()->GetSettings().StartupScene.generic_string() ==
        "levels/Chosen.scene");

    // Renaming/moving the currently configured Primary Scene keeps the reference valid even
    // when the checkbox is unchecked.
    REQUIRE(editor.SaveSceneAs("levels/Moved.scene", false, &error));
    REQUIRE(error.empty());
    REQUIRE(editor.GetActiveProject()->GetSettings().StartupScene.generic_string() ==
        "levels/Moved.scene");
    REQUIRE(EditorConsoleContains(editor, "Updated Primary Scene path: levels/Chosen.scene -> levels/Moved.scene"));

    // The persisted Primary Scene survives closing and reopening the project.
    Mofai::Scene reopenedScene;
    Mofai::Editor::Editor reopened;
    reopened.SetActiveScene(&reopenedScene);
    REQUIRE(reopened.OpenProject(projectFile, &error));
    REQUIRE(error.empty());
    REQUIRE(reopened.GetActiveProject()->GetSettings().StartupScene.generic_string() ==
        "levels/Moved.scene");
    REQUIRE(reopenedScene.FindEntityByName("Initial").has_value());

    // Renaming/moving the scene file through the Content Browser updates the Primary Scene
    // reference and the open scene path.
    std::filesystem::rename(root.Path / "levels/Moved.scene", root.Path / "levels/Renamed.scene");
    reopened.HandleAssetPathMoved("levels/Moved.scene", "levels/Renamed.scene");
    REQUIRE(reopened.GetActiveProject()->GetSettings().StartupScene.generic_string() ==
        "levels/Renamed.scene");
    REQUIRE(EditorConsoleContains(reopened, "Updated Primary Scene path: levels/Moved.scene -> levels/Renamed.scene"));
    REQUIRE(reopened.SaveScene(&error));
    REQUIRE(error.empty());
    REQUIRE_FALSE(std::filesystem::exists(root.Path / "levels/Moved.scene"));
    REQUIRE(std::filesystem::is_regular_file(root.Path / "levels/Renamed.scene"));

    Mofai::Scene persistedScene;
    Mofai::Editor::Editor persisted;
    persisted.SetActiveScene(&persistedScene);
    REQUIRE(persisted.OpenProject(projectFile, &error));
    REQUIRE(persisted.GetActiveProject()->GetSettings().StartupScene.generic_string() ==
        "levels/Renamed.scene");
    REQUIRE(persistedScene.FindEntityByName("Initial").has_value());
}

TEST_CASE("Deleting the configured Primary Scene clears the dangling reference with feedback")
{
    EditorWorkflowTempDir root{"primary_scene_missing"};
    Mofai::Scene scene;
    Mofai::Editor::Editor editor;
    editor.SetActiveScene(&scene);
    std::string error;
    REQUIRE(editor.CreateProject(root.Path, "Missing Primary Project", &error));
    REQUIRE(editor.SaveSceneAs("levels/Main.scene", true, &error));
    REQUIRE(error.empty());
    const auto projectFile = editor.GetActiveProject()->GetProjectFilePath();
    const auto sceneFile = root.Path / "levels/Main.scene";
    REQUIRE(std::filesystem::is_regular_file(sceneFile));
    REQUIRE(std::filesystem::remove(sceneFile));

    Mofai::Scene reopenedScene;
    Mofai::Editor::Editor reopened;
    reopened.SetActiveScene(&reopenedScene);
    REQUIRE(reopened.OpenProject(projectFile, &error));
    REQUIRE(error.empty());
    REQUIRE(reopened.GetActiveProject()->GetSettings().StartupScene.empty());
    REQUIRE(EditorConsoleContains(reopened, "Primary Scene is missing: levels/Main.scene"));
    REQUIRE(EditorConsoleContains(reopened, "Cleared missing Primary Scene reference"));
    REQUIRE(reopenedScene.GetEntities().empty());

    // The cleared reference was persisted; reopening again starts cleanly without warnings.
    Mofai::Scene cleanScene;
    Mofai::Editor::Editor clean;
    clean.SetActiveScene(&cleanScene);
    REQUIRE(clean.OpenProject(projectFile, &error));
    REQUIRE(error.empty());
    REQUIRE(clean.GetActiveProject()->GetSettings().StartupScene.empty());
    REQUIRE_FALSE(EditorConsoleContains(clean, "Primary Scene is missing"));
}

TEST_CASE("Project hub carries and submits CMake root and build configuration selections")
{
    EditorWorkflowTempDir root{"hub_cmake"};
    const std::filesystem::path externalCmake =
        std::filesystem::weakly_canonical(root.Path / "external/CMakeLists.txt");
    WriteEditorFixture(externalCmake,
        "cmake_minimum_required(VERSION 3.16)\nproject(HubExternal LANGUAGES CXX)\n");

    Mofai::Editor::ProjectHub hub;
    Mofai::ProjectCreationOptions createOptions;
    createOptions.CMakeRoot = externalCmake;
    createOptions.BuildConfiguration = "RelWithDebInfo";
    hub.SetCreateOptions(createOptions);
    REQUIRE(hub.GetCreateOptions().CMakeRoot == externalCmake);
    REQUIRE(hub.GetCreateOptions().BuildConfiguration == "RelWithDebInfo");

    const std::filesystem::path createdDir = root.Path / "created";
    std::filesystem::create_directories(createdDir);
    Mofai::Scene createdScene;
    Mofai::Editor::Editor createdEditor;
    createdEditor.SetActiveScene(&createdScene);
    hub.SetCreateName("Hub CMake");
    hub.SetCreateLocation(createdDir);
    hub.SetCreateCMakeRoot(externalCmake);
    hub.SetCreateBuildConfiguration("RelWithDebInfo");
    std::string error;
    REQUIRE(hub.SubmitCreate(createdEditor, &error));
    REQUIRE(error.empty());
    const std::filesystem::path projectRoot = createdEditor.GetActiveProject()->GetRoot();
    const std::filesystem::path projectFile =
        createdEditor.GetActiveProject()->GetProjectFilePath();
    REQUIRE(createdEditor.GetActiveProject()->GetSettings().CMakeRoot == externalCmake);
    REQUIRE(createdEditor.GetActiveProject()->GetSettings().BuildConfiguration == "RelWithDebInfo");
    REQUIRE_FALSE(std::filesystem::exists(projectRoot / "build"));

    // Open can select a different existing CMakeLists.txt and rejects invalid selections.
    WriteEditorFixture(projectRoot / "tools/CMakeLists.txt",
        "cmake_minimum_required(VERSION 3.16)\nproject(HubInternal LANGUAGES CXX)\n");
    Mofai::Scene openScene;
    Mofai::Editor::Editor openEditor;
    openEditor.SetActiveScene(&openScene);
    hub.SetOpenProjectPath(projectFile);
    hub.SetOpenCMakeRoot("tools/CMakeLists.txt");
    REQUIRE(hub.GetOpenCMakeRoot() == "tools/CMakeLists.txt");
    REQUIRE(hub.SubmitOpen(openEditor, &error));
    REQUIRE(error.empty());
    REQUIRE(openEditor.GetActiveProject()->GetSettings().CMakeRoot == "tools/CMakeLists.txt");

    WriteEditorFixture(projectRoot / "tools/WrongName.txt", "not a CMake project\n");
    hub.SetOpenCMakeRoot("tools/WrongName.txt");
    REQUIRE(hub.GetOpenCMakeRoot() == "tools/WrongName.txt");
    REQUIRE_FALSE(hub.SubmitOpen(openEditor, &error));
    REQUIRE(error.find("must be named CMakeLists.txt") != std::string::npos);
    REQUIRE(hub.GetOpenError().find("must be named CMakeLists.txt") != std::string::npos);
    hub.SetOpenCMakeRoot("tools/missing/CMakeLists.txt");
    REQUIRE_FALSE(hub.SubmitOpen(openEditor, &error));
    REQUIRE(error.find("does not exist") != std::string::npos);
    REQUIRE(openEditor.GetActiveProject()->GetSettings().CMakeRoot == "tools/CMakeLists.txt");

    // Import selects an existing folder-local CMakeLists.txt without disturbing user files.
    const std::filesystem::path importedDir = root.Path / "imported";
    WriteEditorFixture(importedDir / "keep.txt", "user content");
    WriteEditorFixture(importedDir / "custom/CMakeLists.txt",
        "cmake_minimum_required(VERSION 3.16)\nproject(HubImported LANGUAGES CXX)\n");
    Mofai::Scene importScene;
    Mofai::Editor::Editor importEditor;
    importEditor.SetActiveScene(&importScene);
    hub.SetImportFolder(importedDir);
    hub.SetImportName("Hub Imported");
    hub.SetImportCMakeRoot("custom/CMakeLists.txt");
    REQUIRE(hub.GetImportCMakeRoot() == "custom/CMakeLists.txt");
    REQUIRE(hub.SubmitImport(importEditor, &error));
    REQUIRE(error.empty());
    REQUIRE(importEditor.GetActiveProject()->GetSettings().CMakeRoot == "custom/CMakeLists.txt");
    REQUIRE(std::filesystem::is_regular_file(importedDir / "Hub-Imported.mofai"));
    REQUIRE(importEditor.GetActiveProject()->GetProjectFilePath().filename() == "Hub-Imported.mofai");
    REQUIRE(std::filesystem::is_regular_file(importedDir / "keep.txt"));
    REQUIRE_FALSE(std::filesystem::exists(importedDir / "assets"));

    const std::filesystem::path badImportDir = root.Path / "bad_import";
    WriteEditorFixture(badImportDir / "Wrong.txt", "not cmake");
    Mofai::Scene badScene;
    Mofai::Editor::Editor badEditor;
    badEditor.SetActiveScene(&badScene);
    hub.SetImportFolder(badImportDir);
    hub.SetImportName("Bad Import");
    hub.SetImportCMakeRoot(badImportDir / "Wrong.txt");
    REQUIRE_FALSE(hub.SubmitImport(badEditor, &error));
    REQUIRE(error.find("CMakeLists.txt") != std::string::npos);
    REQUIRE(hub.GetImportError().find("CMakeLists.txt") != std::string::npos);
    REQUIRE_FALSE(std::filesystem::exists(badImportDir / "Bad-Import.mofai"));
    REQUIRE_FALSE(badEditor.HasActiveProject());
}

TEST_CASE("Play requires an active project and built executable without launching")
{
    Mofai::Editor::Editor editor;
    std::string error;
    REQUIRE_FALSE(editor.PlayProject(&error));
    REQUIRE(error.find("No active project") != std::string::npos);
    REQUIRE(EditorConsoleContains(editor, "Play failed: No active project"));
    editor.StopProject();
    REQUIRE_FALSE(editor.IsGameRunning());

    EditorWorkflowTempDir root{"play_missing"};
    Mofai::Scene scene;
    editor.SetActiveScene(&scene);
    REQUIRE(editor.CreateProject(root.Path, "Unbuilt Project", &error));
    error.clear();
    REQUIRE_FALSE(editor.PlayProject(&error));
    REQUIRE(error.find("No built executable") != std::string::npos);
    REQUIRE(EditorConsoleContains(editor, "No built executable"));
}

#if !defined(_WIN32)
namespace
{
    bool WaitUntil(const std::function<bool()>& predicate, int timeoutMilliseconds = 4000)
    {
        const auto deadline = std::chrono::steady_clock::now() +
            std::chrono::milliseconds(timeoutMilliseconds);
        while (std::chrono::steady_clock::now() < deadline)
        {
            if (predicate())
                return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        return predicate();
    }

    void WriteExecutableScript(
        const std::filesystem::path& path,
        const std::string& contents)
    {
        WriteEditorFixture(path, contents);
        std::error_code permissionsError;
        std::filesystem::permissions(path,
            std::filesystem::perms::owner_all | std::filesystem::perms::group_read |
                std::filesystem::perms::others_read,
            std::filesystem::perm_options::replace,
            permissionsError);
    }

    void SaveFakeBuildMetadata(
        const std::filesystem::path& projectRoot,
        const std::filesystem::path& buildDirectory,
        const std::filesystem::path& executable)
    {
        Mofai::Scripting::ProjectBuildMetadata metadata;
        metadata.CMakeRootFile = projectRoot / "CMakeLists.txt";
        metadata.BuildDirectory = buildDirectory;
        metadata.BuildConfiguration = "Release";
        metadata.TargetName = executable.filename().string();
        metadata.Executable = executable;
        metadata.Executables = {executable};
        std::string metadataError;
        REQUIRE(Mofai::Scripting::ScriptEngine::SaveBuildMetadata(
            projectRoot, metadata, &metadataError));
        REQUIRE(metadataError.empty());
    }
}

TEST_CASE("Play launches the built executable with project info, reports stale builds, and stops it")
{
    EditorWorkflowTempDir root{"play_process"};
    Mofai::Scene scene;
    Mofai::Editor::Editor editor;
    editor.SetActiveScene(&scene);
    Mofai::ProjectCreationOptions options;
    options.BuildConfiguration = "Release";
    options.BuildDirectory = "out/build";
    std::string error;
    REQUIRE(editor.CreateProject(root.Path, "Play Process Project", options, &error));
    REQUIRE(error.empty());
    const std::filesystem::path projectRoot = editor.GetActiveProject()->GetRoot();
    const std::filesystem::path projectFile = editor.GetActiveProject()->GetProjectFilePath();
    const std::filesystem::path buildDirectory = projectRoot / "out/build";
    std::filesystem::create_directories(buildDirectory);
    const std::filesystem::path fakeGame = buildDirectory / "FakeGame";
    const std::filesystem::path launchMarker = projectRoot / "launched.txt";
    WriteExecutableScript(fakeGame,
        "#!/bin/sh\n"
        "printf '%s' \"$1\" > \"" + launchMarker.string() + "\"\n"
        "exec sleep 30\n");
    SaveFakeBuildMetadata(projectRoot, buildDirectory, fakeGame);
    REQUIRE(editor.OpenProject(projectFile, &error));
    REQUIRE(editor.HasBuildMetadata());
    REQUIRE(editor.GetLastBuiltExecutable() == std::filesystem::weakly_canonical(fakeGame));
    REQUIRE_FALSE(editor.IsProjectBuildOutdated());

    REQUIRE(editor.PlayProject(&error));
    REQUIRE(error.empty());
    REQUIRE(EditorConsoleContains(editor, "Launched game executable"));
    REQUIRE(editor.IsGameRunning());
    REQUIRE(WaitUntil([&]() { return std::filesystem::is_regular_file(launchMarker); }));
    REQUIRE(std::filesystem::weakly_canonical(std::filesystem::path{ReadEditorFixture(launchMarker)}) ==
        std::filesystem::weakly_canonical(projectFile));

    // Play refuses a second launch while the first process is running; the editor stays usable.
    error.clear();
    REQUIRE_FALSE(editor.PlayProject(&error));
    REQUIRE(error.find("already running") != std::string::npos);
    REQUIRE(EditorConsoleContains(editor, "already running"));

    editor.StopProject();
    REQUIRE_FALSE(editor.IsGameRunning());
    REQUIRE(EditorConsoleContains(editor, "Stopped game process."));

    // A missing executable is reported instead of launching or rebuilding.
    std::filesystem::remove(fakeGame);
    error.clear();
    REQUIRE_FALSE(editor.PlayProject(&error));
    REQUIRE(error.find("missing") != std::string::npos);
    REQUIRE(EditorConsoleContains(editor, "Play failed: The built executable is missing"));

    // Sources newer than the executable require a rebuild before Play.
    WriteExecutableScript(fakeGame, "#!/bin/sh\nexit 0\n");
    std::error_code timeError;
    std::filesystem::last_write_time(fakeGame,
        std::filesystem::file_time_type::clock::now() - std::chrono::hours(1), timeError);
    REQUIRE_FALSE(timeError);
    WriteEditorFixture(projectRoot / "Source.cpp", "int main() { return 0; }\n");
    REQUIRE(editor.IsProjectBuildOutdated());
    error.clear();
    REQUIRE_FALSE(editor.PlayProject(&error));
    REQUIRE(error.find("outdated") != std::string::npos);
    REQUIRE(EditorConsoleContains(editor, "Play failed: The built executable is outdated"));

    // Changing build configuration or CMake root marks the previous build outdated too.
    std::filesystem::remove(projectRoot / "Source.cpp");
    REQUIRE_FALSE(editor.IsProjectBuildOutdated());
    Mofai::ProjectSettings changedConfig = editor.GetActiveProject()->GetSettings();
    changedConfig.BuildConfiguration = "Debug";
    REQUIRE(editor.UpdateProjectSettings(changedConfig, &error));
    REQUIRE(editor.IsProjectBuildOutdated());
    REQUIRE(editor.UpdateProjectSettings(editor.GetActiveProject()->GetSettings(), &error));
    // Restore the original matching configuration.
    changedConfig.BuildConfiguration = "Release";
    REQUIRE(editor.UpdateProjectSettings(changedConfig, &error));
    REQUIRE_FALSE(editor.IsProjectBuildOutdated());

    WriteEditorFixture(projectRoot / "custom/CMakeLists.txt",
        "cmake_minimum_required(VERSION 3.16)\nproject(CustomRoot LANGUAGES CXX)\n");
    Mofai::ProjectSettings changedRoot = editor.GetActiveProject()->GetSettings();
    changedRoot.CMakeRoot = "custom/CMakeLists.txt";
    REQUIRE(editor.UpdateProjectSettings(changedRoot, &error));
    REQUIRE(editor.IsProjectBuildOutdated());
    error.clear();
    REQUIRE_FALSE(editor.PlayProject(&error));
    REQUIRE(error.find("outdated") != std::string::npos);
    changedRoot.CMakeRoot.clear();
    REQUIRE(editor.UpdateProjectSettings(changedRoot, &error));
    // Changing the configured Build directory also requires a rebuild.
    changedRoot.BuildDirectory = "other/build";
    REQUIRE(editor.UpdateProjectSettings(changedRoot, &error));
    REQUIRE(editor.IsProjectBuildOutdated());
    changedRoot.BuildDirectory = "out/build";
    REQUIRE(editor.UpdateProjectSettings(changedRoot, &error));
    // Remove the temporary alternate CMake file so it no longer marks the build outdated.
    std::filesystem::remove_all(projectRoot / "custom");
    REQUIRE_FALSE(editor.IsProjectBuildOutdated());

    // A launched process that exits reports its final status and returns to the idle state.
    const std::filesystem::path fastExit = buildDirectory / "FastExit";
    WriteExecutableScript(fastExit, "#!/bin/sh\nexit 3\n");
    SaveFakeBuildMetadata(projectRoot, buildDirectory, fastExit);
    REQUIRE(editor.OpenProject(projectFile, &error));
    REQUIRE(editor.PlayProject(&error));
    REQUIRE(WaitUntil([&]() { return !editor.IsGameRunning(); }));
    REQUIRE(EditorConsoleContains(editor, "Game process exited with code 3."));
}
#endif
