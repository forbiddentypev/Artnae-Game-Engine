#include <Project/Project.h>
#include <Project/ProjectManager.h>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
    std::filesystem::path ManagerTestRoot(const char* name)
    {
        return std::filesystem::temp_directory_path() / (std::string{"mofai_project_manager_tests_"} + name);
    }

    void ResetDirectory(const std::filesystem::path& path)
    {
        std::error_code error;
        std::filesystem::remove_all(path, error);
        std::filesystem::create_directories(path, error);
    }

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

    std::uint64_t HashText(std::string_view text)
    {
        return Mofai::HashBytes(std::as_bytes(std::span{text.data(), text.size()}));
    }

    bool Contains(const std::vector<std::string>& values, std::string_view needle)
    {
        return std::any_of(values.begin(), values.end(), [needle](const std::string& value) {
            return value.find(needle) != std::string::npos;
        });
    }

    std::vector<std::pair<std::string, std::string>> SnapshotFiles(const std::filesystem::path& root)
    {
        std::vector<std::pair<std::string, std::string>> snapshot;
        std::error_code error;
        for (std::filesystem::recursive_directory_iterator iterator(root, error), end;
             !error && iterator != end;
             iterator.increment(error))
        {
            if (!iterator->is_regular_file(error) || error)
                continue;
            snapshot.emplace_back(
                iterator->path().lexically_relative(root).generic_string(),
                ReadText(iterator->path()));
        }
        std::sort(snapshot.begin(), snapshot.end());
        return snapshot;
    }

    std::vector<std::string> RootEntryNames(const std::filesystem::path& root)
    {
        std::vector<std::string> names;
        std::error_code error;
        for (std::filesystem::directory_iterator iterator(root, error), end;
             !error && iterator != end;
             iterator.increment(error))
        {
            names.push_back(iterator->path().filename().generic_string());
        }
        std::sort(names.begin(), names.end());
        return names;
    }

    std::size_t CountRootProjectFiles(const std::filesystem::path& root)
    {
        std::size_t count = 0;
        std::error_code error;
        for (std::filesystem::directory_iterator iterator(root, error), end;
             !error && iterator != end;
             iterator.increment(error))
        {
            if (iterator->is_regular_file(error) && !error &&
                iterator->path().extension() == ".mofai")
            {
                ++count;
            }
        }
        return count;
    }
}

TEST_CASE("ProjectManager creates only project metadata without imposing resource directories")
{
    const auto root = ManagerTestRoot("create");
    ResetDirectory(root);

    Mofai::ProjectManager manager;
    std::string error;
    REQUIRE_FALSE(manager.HasActiveProject());
    REQUIRE(manager.GetActiveProject() == nullptr);
    REQUIRE(manager.CreateProject(root, "Infernal Halo", &error));
    REQUIRE(error.empty());
    REQUIRE(manager.HasActiveProject());

    const Mofai::Project* project = manager.GetActiveProject();
    REQUIRE(project != nullptr);
    REQUIRE(project->IsValid());
    REQUIRE(project->GetSettings().Id.IsValid());
    REQUIRE(project->GetSettings().Name == "Infernal Halo");
    REQUIRE(project->GetSettings().Version == "0.1.0");
    REQUIRE(project->GetSettings().AssetDatabase.generic_string() == ".mofai/assets.artdb");
    REQUIRE(project->GetRoot() == std::filesystem::canonical(root));

    const auto expectedProjectFile = std::filesystem::canonical(root) / "Infernal-Halo.mofai";
    REQUIRE(project->GetProjectFilePath() == expectedProjectFile);
    REQUIRE(project->GetDatabasePath() == std::filesystem::canonical(root) / ".mofai/assets.artdb");

    REQUIRE(std::filesystem::is_directory(root / ".mofai"));
    REQUIRE_FALSE(std::filesystem::exists(root / "assets"));
    REQUIRE_FALSE(std::filesystem::exists(root / "scenes"));
    REQUIRE_FALSE(std::filesystem::exists(root / "scripts"));
    REQUIRE(RootEntryNames(root) == std::vector<std::string>{".mofai", "Infernal-Halo.mofai"});
    REQUIRE(std::filesystem::is_regular_file(expectedProjectFile));
    REQUIRE(std::filesystem::is_regular_file(project->GetDatabasePath()));
    REQUIRE(project->GetAssetRegistry().GetRecords().empty());
    REQUIRE(project->GetWarnings().empty());
    REQUIRE(CountRootProjectFiles(root) == 1);

    const std::string contents = ReadText(expectedProjectFile);
    REQUIRE(contents.starts_with("mofai_project 1\n"));
    REQUIRE(contents.find("name = Infernal Halo\n") != std::string::npos);
    REQUIRE(contents.find("root = .\n") != std::string::npos);
    REQUIRE(contents.find("asset_database = .mofai/assets.artdb\n") != std::string::npos);

    Mofai::ProjectFileData loaded;
    REQUIRE(Mofai::ProjectFile::Load(expectedProjectFile, loaded, &error));
    REQUIRE(loaded.Settings == project->GetSettings());
    REQUIRE(loaded.Root == std::filesystem::canonical(root));

    // Re-creating in a non-empty location fails without replacing the active project or adding a .mofai file.
    REQUIRE_FALSE(manager.CreateProject(root, "Second Project", &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE(manager.GetActiveProject() != nullptr);
    REQUIRE(manager.GetActiveProject()->GetSettings().Name == "Infernal Halo");
    REQUIRE(CountRootProjectFiles(root) == 1);
    REQUIRE_FALSE(std::filesystem::exists(root / "Second-Project.mofai"));

    REQUIRE_FALSE(manager.CreateProject(ManagerTestRoot("create_bad_name"), "Bad/Name", &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE(manager.GetActiveProject()->GetSettings().Name == "Infernal Halo");

    std::filesystem::remove_all(root);
}

TEST_CASE("ProjectManager opens projects, restores settings and assets, and supports moved folders")
{
    const auto root = ManagerTestRoot("open");
    ResetDirectory(root);

    Mofai::ProjectManager creator;
    std::string error;
    REQUIRE(creator.CreateProject(root, "Infernal Halo", &error));
    WriteText(root / "assets/hero.png", "hero-bytes");

    Mofai::ProjectManager opener;
    REQUIRE(opener.OpenProject(root / "Infernal-Halo.mofai", &error));
    REQUIRE(error.empty());
    const Mofai::Project* opened = opener.GetActiveProject();
    REQUIRE(opened != nullptr);
    REQUIRE(opened->IsValid());
    REQUIRE(opened->GetSettings() == creator.GetActiveProject()->GetSettings());
    REQUIRE(opened->GetRoot() == std::filesystem::canonical(root));
    REQUIRE(opened->GetAssetRegistry().GetRecords().size() == 1);

    const Mofai::AssetRecord* hero = opened->GetAssetRegistry().FindByPath("assets/hero.png");
    REQUIRE(hero != nullptr);
    REQUIRE(hero->Type == Mofai::AssetType::Texture);
    REQUIRE(hero->ContentHash == HashText("hero-bytes"));
    const Mofai::AssetId heroId = hero->Id;
    REQUIRE(std::filesystem::is_regular_file(opened->GetDatabasePath()));

    // The .mofai project file itself is not indexed as an asset.
    REQUIRE(opened->GetAssetRegistry().FindByPath("Infernal-Halo.mofai") == nullptr);

    // Moving the whole project folder keeps settings and GUIDs valid.
    const auto movedRoot = ManagerTestRoot("open_moved");
    std::error_code filesystemError;
    std::filesystem::remove_all(movedRoot, filesystemError);
    std::filesystem::rename(root, movedRoot);

    Mofai::ProjectManager movedManager;
    REQUIRE(movedManager.OpenProject(movedRoot / "Infernal-Halo.mofai", &error));
    REQUIRE(error.empty());
    const Mofai::Project* moved = movedManager.GetActiveProject();
    REQUIRE(moved != nullptr);
    REQUIRE(moved->GetSettings() == opened->GetSettings());
    REQUIRE(moved->GetRoot() == std::filesystem::canonical(movedRoot));
    REQUIRE(moved->GetDatabasePath() == std::filesystem::canonical(movedRoot) / ".mofai/assets.artdb");
    const Mofai::AssetRecord* movedHero =
        moved->GetAssetRegistry().FindByPath("assets/hero.png");
    REQUIRE(movedHero != nullptr);
    REQUIRE(movedHero->Id == heroId);

    std::filesystem::remove_all(movedRoot);
}

TEST_CASE("ProjectManager imports existing folders without modifying user files")
{
    const auto root = ManagerTestRoot("import");
    ResetDirectory(root);
    WriteText(root / "README.md", "# Existing project\n");
    WriteText(root / "textures/checker.ppm", "P3\n1 1\n255\n255 255 255\n");
    WriteText(root / "shaders/mesh.vert", "void main() {}");
    WriteText(root / "shaders/mesh.frag", "void main() {}");
    WriteText(root / "materials/checker.artmat",
        "vertex = ../shaders/mesh.vert\n"
        "fragment = ../shaders/mesh.frag\n"
        "texture = ../textures/checker.ppm\n");

    const auto snapshot = SnapshotFiles(root);
    REQUIRE(snapshot.size() == 5);

    Mofai::ProjectManager manager;
    std::string error;
    REQUIRE(manager.ImportFolder(root, "Imported Game", &error));
    REQUIRE(error.empty());
    const Mofai::Project* project = manager.GetActiveProject();
    REQUIRE(project != nullptr);
    REQUIRE(project->IsValid());
    REQUIRE(project->GetSettings().Name == "Imported Game");
    REQUIRE(project->GetRoot() == std::filesystem::canonical(root));

    // Only the .mofai file and .mofai folder were added at the project root.
    REQUIRE(std::filesystem::is_regular_file(root / "Imported-Game.mofai"));
    REQUIRE(std::filesystem::is_directory(root / ".mofai"));
    REQUIRE(std::filesystem::is_regular_file(root / ".mofai/assets.artdb"));
    REQUIRE_FALSE(std::filesystem::exists(root / "assets"));
    REQUIRE_FALSE(std::filesystem::exists(root / "scenes"));
    REQUIRE_FALSE(std::filesystem::exists(root / "scripts"));

    const std::vector<std::string> expectedEntries{
        ".mofai", "Imported-Game.mofai", "README.md", "materials", "shaders", "textures"
    };
    REQUIRE(RootEntryNames(root) == expectedEntries);

    for (const auto& [relativePath, contents] : snapshot)
    {
        REQUIRE(std::filesystem::is_regular_file(root / relativePath));
        REQUIRE(ReadText(root / relativePath) == contents);
    }

    const auto& registry = project->GetAssetRegistry();
    REQUIRE(registry.GetRecords().size() == 5);
    REQUIRE(registry.GetWarnings().empty());
    REQUIRE(registry.FindByPath("Imported-Game.mofai") == nullptr);

    const Mofai::AssetRecord* material = registry.FindByPath("materials/checker.artmat");
    const Mofai::AssetRecord* vertex = registry.FindByPath("shaders/mesh.vert");
    const Mofai::AssetRecord* fragment = registry.FindByPath("shaders/mesh.frag");
    const Mofai::AssetRecord* texture = registry.FindByPath("textures/checker.ppm");
    REQUIRE(material != nullptr);
    REQUIRE(vertex != nullptr);
    REQUIRE(fragment != nullptr);
    REQUIRE(texture != nullptr);
    REQUIRE(material->Dependencies.size() == 3);
    REQUIRE(material->Dependencies[0] == vertex->Id);
    REQUIRE(material->Dependencies[1] == fragment->Id);
    REQUIRE(material->Dependencies[2] == texture->Id);

    std::filesystem::remove_all(root);
}

TEST_CASE("ProjectManager import opens an existing .mofai instead of creating a new project")
{
    const auto root = ManagerTestRoot("import_existing_mofai");
    ResetDirectory(root);

    Mofai::ProjectManager creator;
    std::string error;
    REQUIRE(creator.CreateProject(root, "Original Project", &error));
    WriteText(root / "notes.txt", "notes");

    Mofai::ProjectManager importer;
    REQUIRE(importer.ImportFolder(root, "Different Name", &error));
    REQUIRE(error.empty());
    REQUIRE(importer.HasActiveProject());
    const Mofai::Project* project = importer.GetActiveProject();
    REQUIRE(project->GetSettings().Name == "Original Project");
    REQUIRE(project->GetProjectFilePath() == std::filesystem::canonical(root) / "Original-Project.mofai");
    REQUIRE_FALSE(std::filesystem::exists(root / "Different-Name.mofai"));
    REQUIRE(CountRootProjectFiles(root) == 1);
    REQUIRE(project->GetAssetRegistry().FindByPath("notes.txt") != nullptr);

    std::filesystem::remove_all(root);
}

TEST_CASE("ProjectManager derives a valid project name when importing with an empty name")
{
    const auto base = ManagerTestRoot("import_derived");
    ResetDirectory(base);
    const auto folder = base / "My Cool Project";
    std::filesystem::create_directories(folder);
    WriteText(folder / "textures/tile.png", "tile");

    Mofai::ProjectManager manager;
    std::string error;
    REQUIRE(manager.ImportFolder(folder, &error));
    REQUIRE(error.empty());
    const Mofai::Project* project = manager.GetActiveProject();
    REQUIRE(project != nullptr);
    REQUIRE(project->GetSettings().Name == "My Cool Project");
    REQUIRE(std::filesystem::is_regular_file(folder / "My-Cool-Project.mofai"));
    REQUIRE(CountRootProjectFiles(folder) == 1);
    REQUIRE_FALSE(std::filesystem::exists(folder / "assets"));
    REQUIRE(project->GetAssetRegistry().FindByPath("textures/tile.png") != nullptr);

    std::filesystem::remove_all(base);
}

TEST_CASE("ProjectManager recovers from corrupt asset databases and rejects unsupported ones")
{
    const auto root = ManagerTestRoot("corrupt_recovery");
    ResetDirectory(root);

    Mofai::ProjectManager creator;
    std::string error;
    REQUIRE(creator.CreateProject(root, "Recovery Project", &error));
    WriteText(root / "assets/hero.txt", "hero-data");

    Mofai::ProjectManager firstOpen;
    REQUIRE(firstOpen.OpenProject(root / "Recovery-Project.mofai", &error));
    REQUIRE(error.empty());
    const Mofai::AssetRecord* originalHero =
        firstOpen.GetActiveProject()->GetAssetRegistry().FindByPath("assets/hero.txt");
    REQUIRE(originalHero != nullptr);
    const Mofai::AssetId originalHeroId = originalHero->Id;
    const auto databasePath = firstOpen.GetActiveProject()->GetDatabasePath();
    REQUIRE(std::filesystem::is_regular_file(databasePath));

    // Simulate a malformed database left on disk.
    WriteText(databasePath, "this is not an asset database\n");

    Mofai::ProjectManager recovered;
    REQUIRE(recovered.OpenProject(root / "Recovery-Project.mofai", &error));
    REQUIRE(error.empty());
    const Mofai::Project* project = recovered.GetActiveProject();
    REQUIRE(project != nullptr);
    const auto warnings = project->GetWarnings();
    REQUIRE(Contains(warnings, "GUIDs may change"));
    REQUIRE(Contains(warnings, "corrupt"));
    REQUIRE(std::filesystem::is_regular_file(std::filesystem::path{databasePath.string() + ".corrupt"}));

    const Mofai::AssetRecord* rebuiltHero =
        project->GetAssetRegistry().FindByPath("assets/hero.txt");
    REQUIRE(rebuiltHero != nullptr);
    REQUIRE(rebuiltHero->Id != originalHeroId);
    REQUIRE(rebuiltHero->ContentHash == originalHero->ContentHash);
    const Mofai::AssetId rebuiltHeroId = rebuiltHero->Id;

    // The rebuilt database is valid and no longer triggers recovery warnings on the next open.
    Mofai::ProjectManager reopened;
    REQUIRE(reopened.OpenProject(root / "Recovery-Project.mofai", &error));
    REQUIRE(error.empty());
    REQUIRE_FALSE(Contains(reopened.GetActiveProject()->GetWarnings(), "GUIDs may change"));
    const Mofai::AssetRecord* persistedHero =
        reopened.GetActiveProject()->GetAssetRegistry().FindByPath("assets/hero.txt");
    REQUIRE(persistedHero != nullptr);
    REQUIRE(persistedHero->Id == rebuiltHeroId);

    // Unsupported database versions fail to open without overwriting the file or active project.
    WriteText(databasePath, "mofai_assets 999\n");
    const Mofai::ProjectSettings sentinel = reopened.GetActiveProject()->GetSettings();
    REQUIRE_FALSE(reopened.OpenProject(root / "Recovery-Project.mofai", &error));
    REQUIRE(error.find("Unsupported") != std::string::npos);
    REQUIRE(reopened.HasActiveProject());
    REQUIRE(reopened.GetActiveProject()->GetSettings() == sentinel);
    REQUIRE(ReadText(databasePath) == "mofai_assets 999\n");

    std::filesystem::remove_all(root);
}

TEST_CASE("ProjectManager rejects invalid project files and keeps the active project")
{
    const auto root = ManagerTestRoot("invalid_inputs");
    ResetDirectory(root);

    Mofai::ProjectManager manager;
    std::string error;
    REQUIRE(manager.CreateProject(root, "Valid Project", &error));
    const Mofai::ProjectSettings activeSettings = manager.GetActiveProject()->GetSettings();
    const auto activeFile = manager.GetActiveProject()->GetProjectFilePath();

    const auto badFile = ManagerTestRoot("invalid_inputs_bad.mofai");
    WriteText(badFile, "not_a_project 1\n");
    REQUIRE_FALSE(manager.OpenProject(badFile, &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE(manager.HasActiveProject());
    REQUIRE(manager.GetActiveProject()->GetSettings() == activeSettings);
    REQUIRE(manager.GetActiveProject()->GetProjectFilePath() == activeFile);

    REQUIRE_FALSE(manager.OpenProject(root / "missing.mofai", &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE(manager.GetActiveProject()->GetSettings() == activeSettings);

    const auto nonEmpty = ManagerTestRoot("invalid_inputs_nonempty");
    ResetDirectory(nonEmpty);
    WriteText(nonEmpty / "existing.txt", "keep");
    REQUIRE_FALSE(manager.CreateProject(nonEmpty, "New Project", &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE(manager.GetActiveProject()->GetSettings() == activeSettings);
    REQUIRE(ReadText(nonEmpty / "existing.txt") == "keep");
    REQUIRE(CountRootProjectFiles(nonEmpty) == 0);

    REQUIRE_FALSE(manager.ImportFolder(ManagerTestRoot("missing_folder"), "Name", &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE(manager.GetActiveProject()->GetSettings() == activeSettings);

    std::filesystem::remove_all(root);
    std::filesystem::remove(badFile);
    std::filesystem::remove_all(nonEmpty);
}

TEST_CASE("ProjectManager opens legacy .art projects with .artnae metadata without overwriting data")
{
    const auto root = ManagerTestRoot("legacy_project");
    ResetDirectory(root);

    Mofai::ProjectManager creator;
    std::string error;
    REQUIRE(creator.CreateProject(root, "Legacy Game", &error));
    WriteText(root / "assets/hero.txt", "legacy-hero-data");

    Mofai::ProjectManager firstOpen;
    REQUIRE(firstOpen.OpenProject(root / "Legacy-Game.mofai", &error));
    REQUIRE(error.empty());
    const Mofai::AssetId originalHeroId =
        firstOpen.GetActiveProject()->GetAssetRegistry().FindByPath("assets/hero.txt")->Id;

    // Convert the generated project into the old Artnae layout and formats.
    const auto newProjectFile = root / "Legacy-Game.mofai";
    const auto legacyProjectFile = root / "Legacy-Game.art";
    std::error_code filesystemError;
    std::filesystem::rename(root / ".mofai", root / ".artnae", filesystemError);
    REQUIRE_FALSE(filesystemError);
    {
        std::string projectText = ReadText(newProjectFile);
        const std::string oldHeader = "mofai_project 1\n";
        const std::string legacyHeader = "artnae_project 1\n";
        REQUIRE(projectText.starts_with(oldHeader));
        projectText.replace(0, oldHeader.size(), legacyHeader);
        const std::string oldDatabase = ".mofai/assets.artdb";
        const std::string legacyDatabase = ".artnae/assets.artdb";
        const auto databasePosition = projectText.find(oldDatabase);
        REQUIRE(databasePosition != std::string::npos);
        projectText.replace(databasePosition, oldDatabase.size(), legacyDatabase);
        WriteText(legacyProjectFile, projectText);
        std::filesystem::remove(newProjectFile, filesystemError);
    }
    const auto legacyDatabasePath = root / ".artnae/assets.artdb";
    {
        std::string databaseText = ReadText(legacyDatabasePath);
        const std::string oldHeader = "mofai_assets 1\n";
        const std::string legacyHeader = "artnae_assets 1\n";
        REQUIRE(databaseText.starts_with(oldHeader));
        databaseText.replace(0, oldHeader.size(), legacyHeader);
        WriteText(legacyDatabasePath, databaseText);
    }
    const std::string legacyProjectSnapshot = ReadText(legacyProjectFile);
    const std::string legacyDatabaseSnapshot = ReadText(legacyDatabasePath);
    const std::string legacyAssetSnapshot = ReadText(root / "assets/hero.txt");

    Mofai::ProjectManager opener;
    REQUIRE(opener.OpenProject(legacyProjectFile, &error));
    REQUIRE(error.empty());
    const Mofai::Project* project = opener.GetActiveProject();
    REQUIRE(project != nullptr);
    REQUIRE(project->IsValid());
    REQUIRE(project->GetSettings().Name == "Legacy Game");
    REQUIRE(project->GetSettings().AssetDatabase.generic_string() == ".artnae/assets.artdb");
    REQUIRE(project->GetProjectFilePath() == std::filesystem::canonical(legacyProjectFile));
    REQUIRE(project->GetDatabasePath() == std::filesystem::canonical(legacyDatabasePath));
    REQUIRE_FALSE(std::filesystem::exists(root / ".mofai"));
    REQUIRE(ReadText(legacyProjectFile) == legacyProjectSnapshot);
    REQUIRE(ReadText(legacyDatabasePath) == legacyDatabaseSnapshot);
    REQUIRE(ReadText(root / "assets/hero.txt") == legacyAssetSnapshot);
    const Mofai::AssetRecord* hero = project->GetAssetRegistry().FindByPath("assets/hero.txt");
    REQUIRE(hero != nullptr);
    REQUIRE(hero->Id == originalHeroId);

    // Importing the same folder opens the existing legacy project rather than creating new metadata.
    Mofai::ProjectManager importer;
    REQUIRE(importer.ImportFolder(root, "Different Name", &error));
    REQUIRE(error.empty());
    REQUIRE(importer.GetActiveProject()->GetProjectFilePath() ==
        std::filesystem::canonical(legacyProjectFile));
    REQUIRE_FALSE(std::filesystem::exists(root / ".mofai"));
    REQUIRE(ReadText(legacyProjectFile) == legacyProjectSnapshot);

    std::filesystem::remove_all(root);
}
