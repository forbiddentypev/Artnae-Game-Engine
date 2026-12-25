#include <Assets/AssetCatalog.h>
#include <Project/Project.h>
#include <Project/ProjectLayout.h>
#include <Project/ProjectManager.h>
#include <Project/ProjectTemplate.h>
#include <Scripting/ScriptEngine.h>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace
{
    struct WorkflowTempDir
    {
        explicit WorkflowTempDir(const char* name)
            : Path(std::filesystem::temp_directory_path() /
                (std::string{"mofai_project_workflow_"} + name))
        {
            std::error_code error;
            std::filesystem::remove_all(Path, error);
            std::filesystem::create_directories(Path, error);
        }

        ~WorkflowTempDir()
        {
            std::error_code error;
            std::filesystem::remove_all(Path, error);
        }

        std::filesystem::path Path;
    };

    void WriteText(const std::filesystem::path& path, std::string_view contents)
    {
        if (!path.parent_path().empty())
            std::filesystem::create_directories(path.parent_path());
        std::ofstream output(path, std::ios::binary | std::ios::trunc);
        output.write(contents.data(), static_cast<std::streamsize>(contents.size()));
    }

    std::string ReadText(const std::filesystem::path& path)
    {
        std::ifstream input(path, std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    }

    std::vector<std::string> RootEntries(const std::filesystem::path& root)
    {
        std::vector<std::string> entries;
        std::error_code error;
        for (std::filesystem::directory_iterator it(root, error), end; !error && it != end; it.increment(error))
            entries.push_back(it->path().filename().generic_string());
        std::sort(entries.begin(), entries.end());
        return entries;
    }
}

TEST_CASE("Project layout detects existing folders, honors configured locations, and falls back on demand")
{
    WorkflowTempDir detected{"layout_detected"};
    for (const char* folder : {"materials", "shaders", "textures", "models", "scenes", "src", "terrain", "build"})
        std::filesystem::create_directories(detected.Path / folder);

    const Mofai::ProjectResourceLocations inferred =
        Mofai::ResolveProjectLocations(Mofai::ProjectSettings{}, detected.Path);
    REQUIRE(inferred.Materials == "materials");
    REQUIRE(inferred.Shaders == "shaders");
    REQUIRE(inferred.Textures == "textures");
    REQUIRE(inferred.Models == "models");
    REQUIRE(inferred.Scenes == "scenes");
    REQUIRE(inferred.Scripts == "src");
    REQUIRE(inferred.Terrain == "terrain");
    REQUIRE(inferred.Build == "build");

    WorkflowTempDir configured{"layout_configured"};
    std::filesystem::create_directories(configured.Path / "materials");
    std::filesystem::create_directories(configured.Path / "content/shaders");
    Mofai::ProjectSettings settings;
    settings.MaterialsDirectory = "content/custom materials";
    settings.ShadersDirectory = "content/shaders";
    settings.TexturesDirectory = "art/textures";
    settings.ModelsDirectory = "art/models";
    settings.ScenesDirectory = "story/scenes";
    settings.ScriptsDirectory = "game/code";
    settings.TerrainDirectory = "world/terrain";
    settings.BuildDirectory = "out/build";
    const auto custom = Mofai::ResolveProjectLocations(settings, configured.Path);
    REQUIRE(custom.Materials == "content/custom materials");
    REQUIRE(custom.Shaders == "content/shaders");
    REQUIRE(custom.Textures == "art/textures");
    REQUIRE(custom.Models == "art/models");
    REQUIRE(custom.Scenes == "story/scenes");
    REQUIRE(custom.Scripts == "game/code");
    REQUIRE(custom.Terrain == "world/terrain");
    REQUIRE(custom.Build == "out/build");
    REQUIRE(custom.ImportedMaterials() == "content/custom materials/imported");
    REQUIRE(custom.ImportedTextures() == "art/textures/imported");
    REQUIRE(custom.PrimitiveModels() == "art/models/primitives");

    WorkflowTempDir fallback{"layout_fallback"};
    const auto defaults = Mofai::ResolveProjectLocations(Mofai::ProjectSettings{}, fallback.Path);
    REQUIRE(defaults.Materials == "assets/materials");
    REQUIRE(defaults.Shaders == "assets/shaders");
    REQUIRE(defaults.Textures == "assets/textures");
    REQUIRE(defaults.Models == "assets/models");
    REQUIRE(defaults.Scenes.empty());
    REQUIRE(defaults.Scripts == "src");
    REQUIRE(defaults.Terrain == "assets/terrain");
    REQUIRE(defaults.Build == "build");
    REQUIRE(RootEntries(fallback.Path).empty());

    std::string error;
    REQUIRE(Mofai::ValidateProjectResourceDirectory({}, "Materials", &error));
    REQUIRE(error.empty());
    REQUIRE(Mofai::ValidateProjectResourceDirectory("custom/materials", "Materials", &error));
    REQUIRE_FALSE(Mofai::ValidateProjectResourceDirectory("/absolute/materials", "Materials", &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE_FALSE(Mofai::ValidateProjectResourceDirectory("../outside", "Materials", &error));
    REQUIRE_FALSE(error.empty());

    REQUIRE(Mofai::MakeProjectRelativeReference(
        "materials/My.artmat", "shaders/DefaultLit.vert") == "../shaders/DefaultLit.vert");
    REQUIRE(Mofai::MakeProjectRelativeReference(
        "assets/materials/DefaultLit.artmat", "assets/shaders/DefaultLit.vert") ==
        "../shaders/DefaultLit.vert");
}

TEST_CASE("Project files persist optional resource locations while remaining backward compatible")
{
    WorkflowTempDir root{"settings_file"};
    const auto projectPath = root.Path / "Flexible.mofai";
    Mofai::ProjectSettings settings{
        .Id = Mofai::AssetId::Generate(),
        .Name = "Flexible",
        .Version = "1.2.0",
        .StartupScene = "story/intro.scene",
        .AssetDatabase = ".mofai/assets.artdb",
        .MaterialsDirectory = "content/materials",
        .ShadersDirectory = "content/shaders",
        .TexturesDirectory = "content/textures",
        .ModelsDirectory = "content/models",
        .ScenesDirectory = "story/scenes",
        .ScriptsDirectory = "game/code",
        .TerrainDirectory = "world/terrain",
        .BuildDirectory = "out/build"
    };
    std::string error;
    REQUIRE(Mofai::ProjectFile::Save(projectPath, settings, &error));
    REQUIRE(error.empty());
    const std::string text = ReadText(projectPath);
    REQUIRE(text.find("materials_directory = content/materials\n") != std::string::npos);
    REQUIRE(text.find("shaders_directory = content/shaders\n") != std::string::npos);
    REQUIRE(text.find("textures_directory = content/textures\n") != std::string::npos);
    REQUIRE(text.find("models_directory = content/models\n") != std::string::npos);
    REQUIRE(text.find("scenes_directory = story/scenes\n") != std::string::npos);
    REQUIRE(text.find("scripts_directory = game/code\n") != std::string::npos);
    REQUIRE(text.find("terrain_directory = world/terrain\n") != std::string::npos);
    REQUIRE(text.find("build_directory = out/build\n") != std::string::npos);

    Mofai::ProjectFileData loaded;
    REQUIRE(Mofai::ProjectFile::Load(projectPath, loaded, &error));
    REQUIRE(loaded.Settings == settings);

    // Default-location projects emit only the original required keys.
    const auto minimalPath = root.Path / "Minimal.mofai";
    Mofai::ProjectSettings minimal{
        .Id = Mofai::AssetId::Generate(),
        .Name = "Minimal",
        .Version = "0.1.0"
    };
    REQUIRE(Mofai::ProjectFile::Save(minimalPath, minimal, &error));
    const std::string minimalText = ReadText(minimalPath);
    REQUIRE(minimalText.find("_directory") == std::string::npos);
    REQUIRE(Mofai::ProjectFile::Load(minimalPath, loaded, &error));
    REQUIRE(loaded.Settings == minimal);

    // Invalid or escaping configured directories are rejected by both load and save.
    Mofai::ProjectFileData sentinel;
    sentinel.Settings.Name = "Sentinel";
    const std::string malformed = minimalText + "materials_directory = ../outside\n";
    WriteText(root.Path / "BadOptional.mofai", malformed);
    REQUIRE_FALSE(Mofai::ProjectFile::Load(root.Path / "BadOptional.mofai", sentinel, &error));
    REQUIRE(sentinel.Settings.Name == "Sentinel");

    // Saving over an existing project writes a backup beside it.
    REQUIRE(Mofai::ProjectFile::Save(projectPath, settings, &error));
    REQUIRE(error.empty());
    REQUIRE(std::filesystem::is_regular_file(root.Path / "Flexible.mofai.bak"));

    const std::string before = ReadText(projectPath);
    Mofai::ProjectSettings invalid = settings;
    invalid.BuildDirectory = root.Path / "absolute-build";
    REQUIRE_FALSE(Mofai::ProjectFile::Save(projectPath, invalid, &error));
    REQUIRE(ReadText(projectPath) == before);

    // Asset scans treat project backups as metadata rather than assets.
    Mofai::AssetCatalog catalog;
    REQUIRE(catalog.Scan(root.Path, &error));
    for (const auto& asset : catalog.GetAssets())
    {
        REQUIRE(asset.RelativePath.filename().string().find(".mofai") == std::string::npos);
        REQUIRE(asset.RelativePath.filename().string().find(".art") == std::string::npos);
    }
}

TEST_CASE("ProjectManager persists configured locations without creating resource folders")
{
    WorkflowTempDir root{"manager_locations"};
    Mofai::ProjectCreationOptions options;
    options.MaterialsDirectory = "content/materials";
    options.ShadersDirectory = "content/shaders";
    options.TexturesDirectory = "content/textures";
    options.ModelsDirectory = "content/models";
    options.ScenesDirectory = "story/scenes";
    options.ScriptsDirectory = "game/code";
    options.TerrainDirectory = "world/terrain";
    options.BuildDirectory = "out/build";

    Mofai::ProjectManager manager;
    std::string error;
    REQUIRE(manager.CreateProject(root.Path, "Flexible Game", options, &error));
    REQUIRE(error.empty());
    const Mofai::Project* project = manager.GetActiveProject();
    REQUIRE(project != nullptr);
    REQUIRE(project->GetSettings().MaterialsDirectory == "content/materials");
    REQUIRE(project->GetSettings().ShadersDirectory == "content/shaders");
    REQUIRE(project->GetSettings().ScenesDirectory == "story/scenes");
    REQUIRE(project->GetSettings().ScriptsDirectory == "game/code");
    REQUIRE(project->GetSettings().BuildDirectory == "out/build");
    REQUIRE(RootEntries(root.Path) == std::vector<std::string>{".mofai", "Flexible-Game.mofai"});
    REQUIRE_FALSE(std::filesystem::exists(root.Path / "content"));
    REQUIRE_FALSE(std::filesystem::exists(root.Path / "story"));
    REQUIRE_FALSE(std::filesystem::exists(root.Path / "assets"));
    REQUIRE_FALSE(std::filesystem::exists(root.Path / "scenes"));
    REQUIRE_FALSE(std::filesystem::exists(root.Path / "scripts"));

    Mofai::ProjectManager reopened;
    REQUIRE(reopened.OpenProject(root.Path / "Flexible-Game.mofai", &error));
    REQUIRE(reopened.GetActiveProject()->GetSettings() == project->GetSettings());

    Mofai::ProjectSettings updated = reopened.GetActiveProject()->GetSettings();
    updated.MaterialsDirectory = "my assets/materials";
    updated.BuildDirectory = "custom build";
    REQUIRE(reopened.UpdateProjectSettings(updated, &error));
    REQUIRE(error.empty());
    REQUIRE(reopened.GetActiveProject()->GetSettings() == updated);

    Mofai::ProjectFileData onDisk;
    REQUIRE(Mofai::ProjectFile::Load(root.Path / "Flexible-Game.mofai", onDisk, &error));
    REQUIRE(onDisk.Settings == updated);

    Mofai::ProjectSettings invalid = updated;
    invalid.ScriptsDirectory = "../escape";
    std::string invalidError;
    REQUIRE_FALSE(reopened.UpdateProjectSettings(invalid, &invalidError));
    REQUIRE_FALSE(invalidError.empty());
    REQUIRE(reopened.GetActiveProject()->GetSettings() == updated);
    REQUIRE(Mofai::ProjectFile::Load(root.Path / "Flexible-Game.mofai", onDisk, &error));
    REQUIRE(onDisk.Settings == updated);
}

TEST_CASE("C++ project templates generate CMake and source without overwriting existing files")
{
    WorkflowTempDir root{"template_direct"};
    Mofai::ProjectSettings settings{
        .Id = Mofai::AssetId::Generate(),
        .Name = "My Game",
        .Version = "0.1.0",
        .ScriptsDirectory = "game_code"
    };
    const std::filesystem::path fakeEngine = "/opt/Mofai Engine";
    Mofai::GeneratedProjectTemplate generated;
    std::string error;
    REQUIRE(Mofai::GenerateCppProjectTemplate(root.Path, settings, fakeEngine, &generated, &error));
    REQUIRE(error.empty());
    REQUIRE(generated.CMakeLists == root.Path / "CMakeLists.txt");
    REQUIRE(generated.MainSource == root.Path / "game_code/main.cpp");
    REQUIRE(std::filesystem::is_regular_file(generated.CMakeLists));
    REQUIRE(std::filesystem::is_regular_file(generated.MainSource));
    const std::string cmake = ReadText(generated.CMakeLists);
    REQUIRE(cmake.find("project(My_Game LANGUAGES CXX)") != std::string::npos);
    REQUIRE(cmake.find("game_code/main.cpp") != std::string::npos);
    REQUIRE(cmake.find("MofaiRuntime") != std::string::npos);
    REQUIRE(cmake.find(fakeEngine.generic_string()) != std::string::npos);
    const std::string source = ReadText(generated.MainSource);
    REQUIRE(source.find("RuntimeApplication") != std::string::npos);
    REQUIRE(source.find("My-Game.mofai") != std::string::npos);

    // Existing CMakeLists is preserved and reported rather than overwritten.
    const std::string originalCmake = ReadText(generated.CMakeLists);
    Mofai::GeneratedProjectTemplate second;
    std::string secondError;
    REQUIRE_FALSE(Mofai::GenerateCppProjectTemplate(root.Path, settings, fakeEngine, &second, &secondError));
    REQUIRE(secondError.find("already exists") != std::string::npos);
    REQUIRE(ReadText(generated.CMakeLists) == originalCmake);

    // Existing main.cpp is preserved while a missing CMakeLists is generated.
    WorkflowTempDir existingMain{"template_existing_main"};
    WriteText(existingMain.Path / "game_code/main.cpp", "// custom game source\n");
    REQUIRE(Mofai::GenerateCppProjectTemplate(existingMain.Path, settings, fakeEngine, &second, &error));
    REQUIRE(ReadText(existingMain.Path / "game_code/main.cpp") == "// custom game source\n");
    REQUIRE(std::filesystem::is_regular_file(existingMain.Path / "CMakeLists.txt"));

    // ProjectManager creates a complete C++ project on request, honoring custom source/build paths.
    WorkflowTempDir generatedProject{"template_manager"};
    Mofai::ProjectCreationOptions options;
    options.ScriptsDirectory = "source";
    options.BuildDirectory = "out/build";
    options.GenerateCppCMakeProject = true;
    Mofai::ProjectManager manager;
    REQUIRE(manager.CreateProject(generatedProject.Path, "Built Game", options, &error));
    REQUIRE(error.empty());
    REQUIRE(std::filesystem::is_regular_file(generatedProject.Path / "CMakeLists.txt"));
    REQUIRE(std::filesystem::is_regular_file(generatedProject.Path / "source/main.cpp"));
    REQUIRE(std::filesystem::is_regular_file(generatedProject.Path / "Built-Game.mofai"));
    REQUIRE_FALSE(std::filesystem::exists(generatedProject.Path / "out"));
    REQUIRE_FALSE(std::filesystem::exists(generatedProject.Path / "assets"));
    REQUIRE_FALSE(std::filesystem::exists(generatedProject.Path / "scenes"));
    REQUIRE_FALSE(std::filesystem::exists(generatedProject.Path / "scripts"));
    REQUIRE(RootEntries(generatedProject.Path) ==
        std::vector<std::string>{".mofai", "Built-Game.mofai", "CMakeLists.txt", "source"});

    const Mofai::ProjectSettings& stored = manager.GetActiveProject()->GetSettings();
    REQUIRE(stored.ScriptsDirectory == "source");
    REQUIRE(stored.BuildDirectory == "out/build");
    Mofai::Scripting::ScriptEngine engine(generatedProject.Path, stored.BuildDirectory);
    REQUIRE(engine.GetBuildDirectory() == generatedProject.Path / "out/build");

    // Invalid options fail before leaving generated files behind.
    WorkflowTempDir rejected{"template_rejected"};
    Mofai::ProjectCreationOptions badOptions;
    badOptions.ScriptsDirectory = "../escape";
    badOptions.GenerateCppCMakeProject = true;
    Mofai::ProjectManager rejectedManager;
    std::string badError;
    REQUIRE_FALSE(rejectedManager.CreateProject(rejected.Path, "Bad Game", badOptions, &badError));
    REQUIRE_FALSE(badError.empty());
    REQUIRE(RootEntries(rejected.Path).empty());
    REQUIRE_FALSE(rejectedManager.HasActiveProject());
}

TEST_CASE("CMake root and build configuration validate and persist across project workflows")
{
    WorkflowTempDir root{"cmake_root_settings"};
    const std::filesystem::path projectDir = root.Path / "project";
    std::filesystem::create_directories(projectDir);
    const std::filesystem::path externalDir = root.Path / "external_cmake";
    const std::filesystem::path externalCmake = externalDir / "CMakeLists.txt";
    WriteText(externalCmake,
        "cmake_minimum_required(VERSION 3.16)\nproject(ExternalFixture LANGUAGES CXX)\n");
    const std::filesystem::path externalCanonical = std::filesystem::weakly_canonical(externalCmake);

    std::string error;
    std::filesystem::path stored;
    REQUIRE_FALSE(Mofai::ResolveProjectCMakeRootSelection(projectDir, externalDir, stored, &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE_FALSE(Mofai::ResolveProjectCMakeRootSelection(
        projectDir, root.Path / "missing/CMakeLists.txt", stored, &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE_FALSE(Mofai::ValidateProjectCMakeRootSetting("../escape/CMakeLists.txt", &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE_FALSE(Mofai::ValidateProjectCMakeRootSetting("not-cmake.txt", &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE(Mofai::ValidateProjectCMakeRootSetting(externalCmake, &error));
    REQUIRE(Mofai::ValidateProjectCMakeRootSetting("sub/CMakeLists.txt", &error));
    REQUIRE(Mofai::ResolveProjectCMakeRootSelection(projectDir, externalCmake, stored, &error));
    REQUIRE(stored == externalCanonical);
    WriteText(projectDir / "local/CMakeLists.txt", "project(Local CXX)\n");
    REQUIRE(Mofai::ResolveProjectCMakeRootSelection(
        projectDir, projectDir / "local/CMakeLists.txt", stored, &error));
    REQUIRE(stored == "local/CMakeLists.txt");

    // Create rejects an escaping or missing CMake root and persists an existing external one.
    WorkflowTempDir rejected{"cmake_root_rejected"};
    Mofai::ProjectCreationOptions badOptions;
    badOptions.CMakeRoot = rejected.Path / "missing/CMakeLists.txt";
    Mofai::ProjectManager rejectedManager;
    REQUIRE_FALSE(rejectedManager.CreateProject(rejected.Path, "Bad CMake", badOptions, &error));
    REQUIRE(error.find("CMake root") != std::string::npos);
    REQUIRE_FALSE(rejectedManager.HasActiveProject());
    REQUIRE(RootEntries(rejected.Path).empty());

    WorkflowTempDir created{"cmake_root_created"};
    Mofai::ProjectCreationOptions options;
    options.CMakeRoot = externalCmake;
    options.BuildConfiguration = "Release";
    Mofai::ProjectManager manager;
    REQUIRE(manager.CreateProject(created.Path, "Configured Build", options, &error));
    REQUIRE(error.empty());
    const Mofai::ProjectSettings& settings = manager.GetActiveProject()->GetSettings();
    REQUIRE(settings.CMakeRoot == externalCanonical);
    REQUIRE(settings.BuildConfiguration == "Release");
    REQUIRE(Mofai::ResolveProjectCMakeRootFile(settings, created.Path) == externalCanonical);
    REQUIRE_FALSE(std::filesystem::exists(created.Path / "build"));
    REQUIRE_FALSE(std::filesystem::exists(created.Path / "assets"));
    const auto projectFile = manager.GetActiveProject()->GetProjectFilePath();
    const std::string projectText = ReadText(projectFile);
    REQUIRE(projectText.find("cmake_root = " + externalCanonical.generic_string() + "\n") != std::string::npos);
    REQUIRE(projectText.find("build_configuration = Release\n") != std::string::npos);

    // Reopening preserves the configured CMake root and build configuration.
    Mofai::ProjectManager reopened;
    REQUIRE(reopened.OpenProject(projectFile, &error));
    REQUIRE(reopened.GetActiveProject()->GetSettings().CMakeRoot == externalCanonical);
    REQUIRE(reopened.GetActiveProject()->GetSettings().BuildConfiguration == "Release");

    // Updating settings accepts a project-relative existing CMakeLists.txt, validates changes,
    // and leaves the previous persisted value intact on failure.
    const std::filesystem::path internalCmake = created.Path / "sub/CMakeLists.txt";
    WriteText(internalCmake, "cmake_minimum_required(VERSION 3.16)\nproject(Internal CXX)\n");
    Mofai::ProjectSettings updated = reopened.GetActiveProject()->GetSettings();
    updated.CMakeRoot = "sub/CMakeLists.txt";
    updated.BuildConfiguration = "RelWithDebInfo";
    REQUIRE(reopened.UpdateProjectSettings(updated, &error));
    REQUIRE(error.empty());
    REQUIRE(reopened.GetActiveProject()->GetSettings().CMakeRoot == "sub/CMakeLists.txt");
    REQUIRE(reopened.GetActiveProject()->GetSettings().BuildConfiguration == "RelWithDebInfo");
    REQUIRE(Mofai::ResolveProjectCMakeRootFile(
        reopened.GetActiveProject()->GetSettings(), created.Path) ==
        std::filesystem::weakly_canonical(internalCmake));
    REQUIRE(ReadText(projectFile).find("cmake_root = sub/CMakeLists.txt\n") != std::string::npos);

    Mofai::ProjectSettings invalid = reopened.GetActiveProject()->GetSettings();
    invalid.CMakeRoot = "sub/MissingCMakeLists.txt";
    REQUIRE_FALSE(reopened.UpdateProjectSettings(invalid, &error));
    REQUIRE(error.find("CMake root") != std::string::npos);
    REQUIRE(reopened.GetActiveProject()->GetSettings().CMakeRoot == "sub/CMakeLists.txt");
    invalid = reopened.GetActiveProject()->GetSettings();
    invalid.CMakeRoot = "sub/WrongName.txt";
    REQUIRE_FALSE(reopened.UpdateProjectSettings(invalid, &error));
    invalid = reopened.GetActiveProject()->GetSettings();
    invalid.BuildConfiguration = "Bad Config";
    REQUIRE_FALSE(reopened.UpdateProjectSettings(invalid, &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE(reopened.GetActiveProject()->GetSettings().BuildConfiguration == "RelWithDebInfo");

    // Clearing the CMake root restores the default project-root CMakeLists.txt location.
    Mofai::ProjectSettings cleared = reopened.GetActiveProject()->GetSettings();
    cleared.CMakeRoot.clear();
    REQUIRE(reopened.UpdateProjectSettings(cleared, &error));
    REQUIRE(reopened.GetActiveProject()->GetSettings().CMakeRoot.empty());
    REQUIRE(Mofai::ResolveProjectCMakeRootFile(
        reopened.GetActiveProject()->GetSettings(), created.Path) == created.Path / "CMakeLists.txt");
    REQUIRE(ReadText(projectFile).find("cmake_root") == std::string::npos);

    // Opening with an explicit CMake root override validates and persists it.
    const auto persistedFile = reopened.GetActiveProject()->GetProjectFilePath();
    Mofai::ProjectManager openedWithRoot;
    REQUIRE(openedWithRoot.OpenProject(persistedFile, internalCmake, &error));
    REQUIRE(openedWithRoot.GetActiveProject()->GetSettings().CMakeRoot == "sub/CMakeLists.txt");
    Mofai::ProjectManager badOpen;
    REQUIRE_FALSE(badOpen.OpenProject(persistedFile, externalDir, &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE_FALSE(badOpen.HasActiveProject());

    // Importing an existing folder keeps user files and resolves project-relative CMake roots.
    WorkflowTempDir imported{"cmake_root_import"};
    WriteText(imported.Path / "user_data.txt", "keep me");
    WriteText(imported.Path / "build_src/CMakeLists.txt",
        "cmake_minimum_required(VERSION 3.16)\nproject(Imported CXX)\n");
    Mofai::ProjectManager importManager;
    REQUIRE(importManager.ImportFolder(imported.Path, "Imported", "build_src/CMakeLists.txt", &error));
    REQUIRE(error.empty());
    REQUIRE(importManager.GetActiveProject()->GetSettings().CMakeRoot == "build_src/CMakeLists.txt");
    REQUIRE(ReadText(imported.Path / "user_data.txt") == "keep me");
    REQUIRE(std::filesystem::is_regular_file(imported.Path / "Imported.mofai"));
    REQUIRE(std::filesystem::is_regular_file(imported.Path / ".mofai/assets.artdb"));
    REQUIRE_FALSE(std::filesystem::exists(imported.Path / "assets"));
    REQUIRE_FALSE(std::filesystem::exists(imported.Path / "scenes"));

    WorkflowTempDir generatedConflict{"cmake_root_conflict"};
    Mofai::ProjectCreationOptions conflictOptions;
    conflictOptions.CMakeRoot = externalCmake;
    conflictOptions.GenerateCppCMakeProject = true;
    Mofai::ProjectManager conflictManager;
    REQUIRE_FALSE(conflictManager.CreateProject(generatedConflict.Path, "Conflict", conflictOptions, &error));
    REQUIRE(error.find("Choose either") != std::string::npos);
    REQUIRE_FALSE(conflictManager.HasActiveProject());
    REQUIRE(RootEntries(generatedConflict.Path).empty());

    // Legacy project files without the optional keys still load with defaults.
    WorkflowTempDir legacy{"cmake_root_legacy"};
    const Mofai::AssetId legacyId = Mofai::AssetId::Generate();
    WriteText(legacy.Path / "Legacy.mofai",
        "mofai_project 1\n"
        "id = " + legacyId.ToString() + "\n"
        "name = Legacy\n"
        "version = 0.1.0\n"
        "root = .\n"
        "asset_database = .mofai/assets.artdb\n"
        "startup_scene = \n");
    Mofai::ProjectManager legacyManager;
    REQUIRE(legacyManager.OpenProject(legacy.Path / "Legacy.mofai", &error));
    REQUIRE(legacyManager.GetActiveProject()->GetSettings().CMakeRoot.empty());
    REQUIRE(legacyManager.GetActiveProject()->GetSettings().BuildConfiguration.empty());
}

TEST_CASE("ScriptEngine builds a configured external CMake root and tracks executable metadata")
{
    WorkflowTempDir root{"configured_build"};
    const std::filesystem::path projectDir = root.Path / "project";
    const std::filesystem::path externalDir = root.Path / "external_game";
    std::filesystem::create_directories(projectDir);
    WriteText(externalDir / "CMakeLists.txt",
        "cmake_minimum_required(VERSION 3.16)\n"
        "project(ExternalFixture LANGUAGES CXX)\n"
        "add_executable(ExternalFixture main.cpp)\n");
    WriteText(externalDir / "main.cpp", "int main() { return 0; }\n");
    const std::filesystem::path cmakeRoot = externalDir / "CMakeLists.txt";

    Mofai::Scripting::ScriptEngine engine(projectDir, "out/build", cmakeRoot, "Release");
    const Mofai::Scripting::BuildResult result = engine.BuildCurrentProject();
    INFO(result.Output);
    REQUIRE(result.Success);
    REQUIRE(result.Executable.filename().string().find("ExternalFixture") != std::string::npos);
    std::error_code filesystemError;
    REQUIRE(std::filesystem::is_regular_file(result.Executable, filesystemError));
    REQUIRE_FALSE(filesystemError);
    REQUIRE(std::find(result.Executables.begin(), result.Executables.end(), result.Executable) !=
        result.Executables.end());
    REQUIRE(result.BuildConfiguration == "Release");

    Mofai::Scripting::ProjectBuildMetadata metadata;
    std::string error;
    REQUIRE(Mofai::Scripting::ScriptEngine::LoadBuildMetadata(projectDir, metadata, &error));
    REQUIRE(error.empty());
    REQUIRE(metadata.CMakeRootFile == std::filesystem::weakly_canonical(cmakeRoot));
    REQUIRE(metadata.BuildDirectory == std::filesystem::weakly_canonical(projectDir / "out/build"));
    REQUIRE(metadata.BuildConfiguration == "Release");
    REQUIRE(metadata.TargetName == "ExternalFixture");
    REQUIRE(metadata.Executable == result.Executable);
    REQUIRE(metadata.Executables == result.Executables);

    const std::string metadataText = ReadText(projectDir / ".mofai/build_metadata.txt");
    REQUIRE(metadataText.find("build_directory = out/build\n") != std::string::npos);
    REQUIRE(metadataText.find("cmake_root = " + std::filesystem::weakly_canonical(cmakeRoot).generic_string() + "\n") !=
        std::string::npos);
    REQUIRE(metadataText.find("build_configuration = Release\n") != std::string::npos);
    REQUIRE(metadataText.find("target = ExternalFixture\n") != std::string::npos);
    REQUIRE(metadataText.find("executable = out/build/") != std::string::npos);

    REQUIRE_FALSE(Mofai::Scripting::ScriptEngine::IsBuildOutdated(
        projectDir, metadata, cmakeRoot, "Release"));
    REQUIRE(Mofai::Scripting::ScriptEngine::IsBuildOutdated(
        projectDir, metadata, cmakeRoot, "Debug"));

    // A different configured CMake root is reported as outdated even without newer sources.
    const std::filesystem::path otherDir = root.Path / "other_game";
    WriteText(otherDir / "CMakeLists.txt",
        "cmake_minimum_required(VERSION 3.16)\nproject(Other LANGUAGES CXX)\n");
    REQUIRE(Mofai::Scripting::ScriptEngine::IsBuildOutdated(
        projectDir, metadata, otherDir / "CMakeLists.txt", "Release"));

    // Newer source files than the built executable mark the build as outdated.
    const auto executableWriteTime = std::filesystem::last_write_time(result.Executable);
    std::filesystem::last_write_time(
        externalDir / "main.cpp", executableWriteTime + std::chrono::seconds(5), filesystemError);
    REQUIRE_FALSE(filesystemError);
    REQUIRE(Mofai::Scripting::ScriptEngine::IsBuildOutdated(
        projectDir, metadata, cmakeRoot, "Release"));

    // A build directory configured for another CMake project is rejected instead of silently
    // building the wrong target.
    Mofai::Scripting::ScriptEngine mismatched(projectDir, "out/build", otherDir / "CMakeLists.txt", "Release");
    const Mofai::Scripting::BuildResult mismatchResult = mismatched.BuildCurrentProject();
    REQUIRE_FALSE(mismatchResult.Success);
    REQUIRE(mismatchResult.Output.find("different CMake project") != std::string::npos);

    // Missing configured CMakeLists.txt is reported clearly and never walks up.
    Mofai::Scripting::ScriptEngine missingRoot(
        projectDir, "out/other", root.Path / "missing/CMakeLists.txt", "Release");
    const Mofai::Scripting::BuildResult missingResult = missingRoot.BuildCurrentProject();
    REQUIRE_FALSE(missingResult.Success);
    REQUIRE(missingResult.Output.find("configured CMake root file not found") != std::string::npos);
}
