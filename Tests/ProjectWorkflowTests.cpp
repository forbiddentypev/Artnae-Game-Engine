#include <Assets/AssetCatalog.h>
#include <Core/EngineVersion.h>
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
    REQUIRE(inferred.Build == ".build");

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
    REQUIRE(custom.Build == ".build");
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
    REQUIRE(defaults.Build == ".build");
    REQUIRE(RootEntries(fallback.Path).empty());

    std::string error;
    std::filesystem::path resolvedBuild;
    REQUIRE(Mofai::ValidateProjectBuildDirectory(fallback.Path, {}, resolvedBuild, &error));
    REQUIRE(resolvedBuild == std::filesystem::weakly_canonical(fallback.Path / ".build"));
    REQUIRE(Mofai::ValidateProjectBuildDirectory(fallback.Path, ".build", resolvedBuild, &error));
    REQUIRE(resolvedBuild == std::filesystem::weakly_canonical(fallback.Path / ".build"));
    REQUIRE_FALSE(Mofai::ValidateProjectBuildDirectory(fallback.Path, ".", resolvedBuild, &error));
    REQUIRE_FALSE(Mofai::ValidateProjectBuildDirectory(fallback.Path, "../outside", resolvedBuild, &error));
    REQUIRE_FALSE(Mofai::ValidateProjectBuildDirectory(
        fallback.Path, fallback.Path.parent_path() / "outside", resolvedBuild, &error));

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

TEST_CASE("C++ project templates use find_package(Mofai) without add_subdirectory or overwriting files")
{
    WorkflowTempDir root{"template_direct"};
    Mofai::ProjectSettings settings{
        .Id = Mofai::AssetId::Generate(),
        .Name = "My Game",
        .Version = "0.1.0",
        .ScriptsDirectory = "game_code"
    };
    const std::filesystem::path fakeSdk = "/opt/Mofai SDK/lib/cmake/Mofai";
    Mofai::GeneratedProjectTemplate generated;
    std::string error;
    REQUIRE(Mofai::GenerateCppProjectTemplate(root.Path, settings, fakeSdk, &generated, &error));
    REQUIRE(error.empty());
    REQUIRE(generated.CMakeLists == root.Path / "CMakeLists.txt");
    REQUIRE(generated.MainSource == root.Path / "game_code/main.cpp");
    REQUIRE(std::filesystem::is_regular_file(generated.CMakeLists));
    REQUIRE(std::filesystem::is_regular_file(generated.MainSource));
    const std::string cmake = ReadText(generated.CMakeLists);
    REQUIRE(cmake.find("project(My_Game LANGUAGES CXX)") != std::string::npos);
    REQUIRE(cmake.find("game_code/main.cpp") != std::string::npos);
    REQUIRE(cmake.find("find_package(Mofai REQUIRED)") != std::string::npos);
    REQUIRE(cmake.find("Mofai::Runtime") != std::string::npos);
    REQUIRE(cmake.find("add_subdirectory") == std::string::npos);
    REQUIRE(cmake.find(fakeSdk.generic_string()) != std::string::npos);
    const std::string source = ReadText(generated.MainSource);
    REQUIRE(source.find("RuntimeApplication") != std::string::npos);
    REQUIRE(source.find("My-Game.mofai") != std::string::npos);

    // Existing CMakeLists is preserved and reported rather than overwritten.
    const std::string originalCmake = ReadText(generated.CMakeLists);
    Mofai::GeneratedProjectTemplate second;
    std::string secondError;
    REQUIRE_FALSE(Mofai::GenerateCppProjectTemplate(root.Path, settings, fakeSdk, &second, &secondError));
    REQUIRE(secondError.find("already exists") != std::string::npos);
    REQUIRE(ReadText(generated.CMakeLists) == originalCmake);

    // Existing main.cpp is preserved while a missing CMakeLists is generated.
    WorkflowTempDir existingMain{"template_existing_main"};
    WriteText(existingMain.Path / "game_code/main.cpp", "// custom game source\n");
    REQUIRE(Mofai::GenerateCppProjectTemplate(existingMain.Path, settings, fakeSdk, &second, &error));
    REQUIRE(ReadText(existingMain.Path / "game_code/main.cpp") == "// custom game source\n");
    REQUIRE(std::filesystem::is_regular_file(existingMain.Path / "CMakeLists.txt"));

    // ResolveMofaiPackageDirectory recognizes both direct config directories and install prefixes.
    WorkflowTempDir sdkProbe{"sdk_probe"};
    WriteText(sdkProbe.Path / "lib/cmake/Mofai/MofaiConfig.cmake", "# stub\n");
    REQUIRE(Mofai::ResolveMofaiPackageDirectory(sdkProbe.Path) ==
        std::filesystem::canonical(sdkProbe.Path / "lib/cmake/Mofai"));
    REQUIRE(Mofai::ResolveMofaiPackageDirectory(sdkProbe.Path / "lib/cmake/Mofai") ==
        std::filesystem::canonical(sdkProbe.Path / "lib/cmake/Mofai"));
    REQUIRE(Mofai::ResolveMofaiPackageDirectory(root.Path).empty());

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
    REQUIRE(Mofai::ResolveProjectLocations(stored, generatedProject.Path).Build == ".build");
    Mofai::Scripting::ScriptEngine engine(generatedProject.Path);
    REQUIRE(engine.GetBuildDirectory() == generatedProject.Path / ".build");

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

TEST_CASE("Legacy cmake_root is ignored safely and project build configuration persists")
{
    WorkflowTempDir root{"cmake_config_settings"};
    std::string error;

    // Build configuration still validates and persists.
    WorkflowTempDir created{"cmake_config_created"};
    Mofai::ProjectCreationOptions options;
    options.BuildConfiguration = "Release";
    Mofai::ProjectManager manager;
    REQUIRE(manager.CreateProject(created.Path, "Configured Build", options, &error));
    REQUIRE(error.empty());
    const Mofai::ProjectSettings& settings = manager.GetActiveProject()->GetSettings();
    REQUIRE(settings.BuildConfiguration == "Release");
    REQUIRE(Mofai::GetProjectCMakeListsFile(created.Path) == created.Path / "CMakeLists.txt");
    REQUIRE(Mofai::GetProjectBuildDirectory(created.Path) == created.Path / ".build");
    REQUIRE_FALSE(std::filesystem::exists(created.Path / ".build"));
    REQUIRE_FALSE(std::filesystem::exists(created.Path / "build"));
    REQUIRE_FALSE(std::filesystem::exists(created.Path / "assets"));
    const auto projectFile = manager.GetActiveProject()->GetProjectFilePath();
    const std::string projectText = ReadText(projectFile);
    REQUIRE(projectText.find("cmake_root") == std::string::npos);
    REQUIRE(projectText.find("build_configuration = Release\n") != std::string::npos);

    Mofai::ProjectManager reopened;
    REQUIRE(reopened.OpenProject(projectFile, &error));
    REQUIRE(reopened.GetActiveProject()->GetSettings().BuildConfiguration == "Release");

    Mofai::ProjectSettings updated = reopened.GetActiveProject()->GetSettings();
    updated.BuildConfiguration = "RelWithDebInfo";
    REQUIRE(reopened.UpdateProjectSettings(updated, &error));
    REQUIRE(reopened.GetActiveProject()->GetSettings().BuildConfiguration == "RelWithDebInfo");

    Mofai::ProjectSettings invalid = reopened.GetActiveProject()->GetSettings();
    invalid.BuildConfiguration = "Bad Config";
    REQUIRE_FALSE(reopened.UpdateProjectSettings(invalid, &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE(reopened.GetActiveProject()->GetSettings().BuildConfiguration == "RelWithDebInfo");

    // Legacy project files with an obsolete external cmake_root still open safely, ignore the
    // obsolete setting, and omit it when saved again.
    WorkflowTempDir legacy{"cmake_root_legacy"};
    const Mofai::AssetId legacyId = Mofai::AssetId::Generate();
    WriteText(legacy.Path / "Legacy.mofai",
        "mofai_project 1\n"
        "id = " + legacyId.ToString() + "\n"
        "name = Legacy\n"
        "version = 0.1.0\n"
        "root = .\n"
        "asset_database = .mofai/assets.artdb\n"
        "startup_scene = \n"
        "cmake_root = /some/removed/external/CMakeLists.txt\n");
    Mofai::ProjectManager legacyManager;
    REQUIRE(legacyManager.OpenProject(legacy.Path / "Legacy.mofai", &error));
    REQUIRE(error.empty());
    REQUIRE(legacyManager.GetActiveProject()->GetSettings().BuildConfiguration.empty());
    REQUIRE(legacyManager.UpdateProjectSettings(legacyManager.GetActiveProject()->GetSettings(), &error));
    REQUIRE(ReadText(legacy.Path / "Legacy.mofai").find("cmake_root") == std::string::npos);
}

TEST_CASE("ScriptEngine builds project-root CMakeLists into .build and validates build directory")
{
    WorkflowTempDir root{"configured_build"};
    const std::filesystem::path projectDir = root.Path / "project";
    WriteText(projectDir / "CMakeLists.txt",
        "cmake_minimum_required(VERSION 3.16)\n"
        "project(RootFixture LANGUAGES CXX)\n"
        "add_executable(RootFixture main.cpp)\n");
    WriteText(projectDir / "main.cpp", "int main() { return 0; }\n");
    const std::filesystem::path cmakeRoot = projectDir / "CMakeLists.txt";

    // Build directory resolving outside the project root is rejected.
    Mofai::Scripting::ScriptEngine escapingRelative(projectDir, "../outside_build", "Release");
    const Mofai::Scripting::BuildResult relEscape = escapingRelative.BuildCurrentProject();
    REQUIRE_FALSE(relEscape.Success);
    REQUIRE(relEscape.Output.find("inside the project root") != std::string::npos);

    Mofai::Scripting::ScriptEngine escapingAbsolute(
        projectDir, root.Path / "outside_build", "Release");
    const Mofai::Scripting::BuildResult absEscape = escapingAbsolute.BuildCurrentProject();
    REQUIRE_FALSE(absEscape.Success);
    REQUIRE(absEscape.Output.find("inside the project root") != std::string::npos);

    // Default build directory is hidden ".build/" inside the project root.
    Mofai::Scripting::ScriptEngine engine(projectDir, {}, "Release");
    REQUIRE(engine.GetBuildDirectory() == projectDir / ".build");
    REQUIRE(engine.ResolveCMakeListsFile() == cmakeRoot);
    const Mofai::Scripting::BuildResult result = engine.BuildCurrentProject();
    INFO(result.Output);
    REQUIRE(result.Success);
    REQUIRE(result.Executable.filename().string().find("RootFixture") != std::string::npos);
    std::error_code filesystemError;
    REQUIRE(std::filesystem::is_regular_file(result.Executable, filesystemError));
    REQUIRE_FALSE(filesystemError);
    REQUIRE(std::filesystem::is_directory(projectDir / ".build", filesystemError));
    REQUIRE_FALSE(std::filesystem::exists(projectDir / "build"));
    REQUIRE(std::find(result.Executables.begin(), result.Executables.end(), result.Executable) !=
        result.Executables.end());
    REQUIRE(result.BuildConfiguration == "Release");

    Mofai::Scripting::ProjectBuildMetadata metadata;
    std::string error;
    REQUIRE(Mofai::Scripting::ScriptEngine::LoadBuildMetadata(projectDir, metadata, &error));
    REQUIRE(error.empty());
    REQUIRE(metadata.CMakeRootFile == std::filesystem::weakly_canonical(cmakeRoot));
    REQUIRE(metadata.BuildDirectory == std::filesystem::weakly_canonical(projectDir / ".build"));
    REQUIRE(metadata.BuildConfiguration == "Release");
    REQUIRE(metadata.TargetName == "RootFixture");
    REQUIRE(metadata.Executable == result.Executable);
    REQUIRE(metadata.Executables == result.Executables);

    const std::string metadataText = ReadText(projectDir / ".mofai/build_metadata.txt");
    REQUIRE(metadataText.find("build_directory = .build\n") != std::string::npos);
    REQUIRE(metadataText.find("cmake_root = CMakeLists.txt\n") != std::string::npos);
    REQUIRE(metadataText.find("build_configuration = Release\n") != std::string::npos);
    REQUIRE(metadataText.find("target = RootFixture\n") != std::string::npos);
    REQUIRE(metadataText.find("executable = .build/") != std::string::npos);

    REQUIRE_FALSE(Mofai::Scripting::ScriptEngine::IsBuildOutdated(
        projectDir, metadata, "Release", projectDir / ".build"));
    REQUIRE(Mofai::Scripting::ScriptEngine::IsBuildOutdated(
        projectDir, metadata, "Debug", projectDir / ".build"));
    REQUIRE(Mofai::Scripting::ScriptEngine::IsBuildOutdated(
        projectDir, metadata, "Release", projectDir / "other_build"));

    // Newer source files than the built executable mark the build as outdated.
    const auto executableWriteTime = std::filesystem::last_write_time(result.Executable);
    std::filesystem::last_write_time(
        projectDir / "main.cpp", executableWriteTime + std::chrono::seconds(5), filesystemError);
    REQUIRE_FALSE(filesystemError);
    REQUIRE(Mofai::Scripting::ScriptEngine::IsBuildOutdated(
        projectDir, metadata, "Release", projectDir / ".build"));

    // A stale metadata entry referencing an external CMake root is reported as outdated.
    Mofai::Scripting::ProjectBuildMetadata staleExternal = metadata;
    staleExternal.CMakeRootFile = root.Path / "other_game/CMakeLists.txt";
    REQUIRE(Mofai::Scripting::ScriptEngine::IsBuildOutdated(
        projectDir, staleExternal, "Release", projectDir / ".build"));

    // Missing project-root CMakeLists.txt is reported clearly.
    WorkflowTempDir emptyProject{"missing_cmake"};
    Mofai::Scripting::ScriptEngine missingEngine(emptyProject.Path);
    const Mofai::Scripting::BuildResult missingResult = missingEngine.BuildCurrentProject();
    REQUIRE_FALSE(missingResult.Success);
    REQUIRE(missingResult.Output.find("no CMakeLists.txt found") != std::string::npos);
}

TEST_CASE("Engine version parsing, recording, and mismatch protection work without silent migration")
{
    REQUIRE(Mofai::ParseEngineVersion("0.1.0").has_value());
    REQUIRE(Mofai::ParseEngineVersion("1.2.3-rc1").has_value());
    REQUIRE_FALSE(Mofai::ParseEngineVersion("").has_value());
    REQUIRE_FALSE(Mofai::ParseEngineVersion("abc").has_value());

    REQUIRE(Mofai::CheckEngineVersionCompatibility("0.1.0", "0.1.0").Status ==
        Mofai::EngineVersionCompatibility::Match);
    REQUIRE_FALSE(Mofai::CheckEngineVersionCompatibility("0.1.0", "0.1.0").RequiresConfirmation());
    REQUIRE(Mofai::CheckEngineVersionCompatibility("", "0.1.0").Status ==
        Mofai::EngineVersionCompatibility::Unspecified);
    REQUIRE_FALSE(Mofai::CheckEngineVersionCompatibility("", "0.1.0").RequiresConfirmation());
    REQUIRE(Mofai::CheckEngineVersionCompatibility("0.1.0", "0.1.2").Status ==
        Mofai::EngineVersionCompatibility::DifferentPatch);
    REQUIRE(Mofai::CheckEngineVersionCompatibility("0.1.0", "0.2.0").Status ==
        Mofai::EngineVersionCompatibility::DifferentMinor);
    REQUIRE(Mofai::CheckEngineVersionCompatibility("0.1.0", "1.0.0").Status ==
        Mofai::EngineVersionCompatibility::DifferentMajor);
    REQUIRE(Mofai::CheckEngineVersionCompatibility("2.0.0", "0.1.0").Status ==
        Mofai::EngineVersionCompatibility::NewerThanEngine);
    REQUIRE(Mofai::CheckEngineVersionCompatibility("2.0.0", "0.1.0").RequiresConfirmation());

    // Newly created projects record the running engine version.
    WorkflowTempDir created{"engine_version_created"};
    Mofai::ProjectManager manager;
    std::string error;
    REQUIRE(manager.CreateProject(created.Path, "Versioned Game", &error));
    REQUIRE(manager.GetActiveProject()->GetSettings().EngineVersion ==
        Mofai::GetEngineVersionString());
    const std::string createdText = ReadText(created.Path / "Versioned-Game.mofai");
    REQUIRE(createdText.find("engine_version = " + std::string{Mofai::GetEngineVersionString()} + "\n") !=
        std::string::npos);

    // Projects recording a different engine version require explicit opt-in and keep their version.
    WorkflowTempDir mismatch{"engine_version_mismatch"};
    const auto mismatchFile = mismatch.Path / "Future.mofai";
    const Mofai::AssetId id = Mofai::AssetId::Generate();
    const std::string futureText =
        "mofai_project 1\n"
        "id = " + id.ToString() + "\n"
        "name = Future\n"
        "version = 0.1.0\n"
        "engine_version = 9.0.0\n"
        "root = .\n"
        "asset_database = .mofai/assets.artdb\n"
        "startup_scene = \n";
    WriteText(mismatchFile, futureText);

    Mofai::EngineVersionCheck check;
    REQUIRE(Mofai::ProjectManager::InspectProjectVersion(mismatchFile, check, &error));
    REQUIRE(check.Status == Mofai::EngineVersionCompatibility::NewerThanEngine);
    REQUIRE(check.RequiresConfirmation());

    Mofai::ProjectManager opener;
    REQUIRE_FALSE(opener.OpenProject(mismatchFile, &error));
    REQUIRE_FALSE(opener.HasActiveProject());
    REQUIRE(error.find("9.0.0") != std::string::npos);
    REQUIRE(ReadText(mismatchFile) == futureText);

    REQUIRE(opener.OpenProject(
        mismatchFile, Mofai::ProjectOpenOptions{.AllowEngineVersionMismatch = true}, &error));
    REQUIRE(opener.HasActiveProject());
    REQUIRE(opener.GetActiveProject()->GetSettings().EngineVersion == "9.0.0");
    REQUIRE(opener.GetActiveProject()->GetVersionCheck().RequiresConfirmation());
    REQUIRE_FALSE(opener.GetActiveProject()->GetProjectWarnings().empty());
    REQUIRE(ReadText(mismatchFile) == futureText);

    // Legacy projects without engine_version still open without modifying the file.
    WorkflowTempDir legacy{"engine_version_legacy"};
    const auto legacyFile = legacy.Path / "LegacyNoEngine.mofai";
    const std::string legacyText =
        "mofai_project 1\n"
        "id = " + Mofai::AssetId::Generate().ToString() + "\n"
        "name = LegacyNoEngine\n"
        "version = 0.1.0\n"
        "root = .\n"
        "asset_database = .mofai/assets.artdb\n"
        "startup_scene = \n";
    WriteText(legacyFile, legacyText);
    Mofai::ProjectManager legacyOpener;
    REQUIRE(legacyOpener.OpenProject(legacyFile, &error));
    REQUIRE(legacyOpener.GetActiveProject()->GetSettings().EngineVersion.empty());
    REQUIRE(legacyOpener.GetActiveProject()->GetVersionCheck().Status ==
        Mofai::EngineVersionCompatibility::Unspecified);
    REQUIRE(ReadText(legacyFile) == legacyText);
}
