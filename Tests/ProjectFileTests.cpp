#include <Project/Project.h>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
    std::filesystem::path ProjectTestRoot(const char* name)
    {
        return std::filesystem::temp_directory_path() / (std::string{"artnae_project_file_tests_"} + name);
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

    std::string ValidProjectText(const Artnae::AssetId& id = Artnae::AssetId::Generate())
    {
        return "artnae_project 1\n"
            "id = " + id.ToString() + "\n"
            "name = Infernal Halo\n"
            "version = 0.1.0\n"
            "root = .\n"
            "asset_database = .artnae/assets.artdb\n"
            "startup_scene =\n";
    }
}

TEST_CASE("Project file round-trips settings, creates backups, and remains valid after moving folders")
{
    const auto root = ProjectTestRoot("roundtrip");
    ResetDirectory(root);

    Artnae::ProjectSettings settings{
        .Id = Artnae::AssetId::Generate(),
        .Name = "Infernal Halo",
        .Version = "0.2.0",
        .StartupScene = "scenes/main.scene",
        .AssetDatabase = ".artnae/assets.artdb"
    };
    const auto fileName = Artnae::ProjectFile::DeriveProjectFileName(settings.Name);
    REQUIRE(fileName == "Infernal-Halo.art");
    const auto projectPath = root / fileName;

    std::string error;
    REQUIRE(Artnae::ProjectFile::Save(projectPath, settings, &error));
    REQUIRE(error.empty());
    REQUIRE(std::filesystem::is_regular_file(projectPath));
    REQUIRE_FALSE(std::filesystem::exists(std::filesystem::path{projectPath.string() + ".tmp"}));

    const std::string text = ReadText(projectPath);
    REQUIRE(text.starts_with("artnae_project 1\n"));
    REQUIRE(text.find("id = " + settings.Id.ToString() + "\n") != std::string::npos);
    REQUIRE(text.find("name = Infernal Halo\n") != std::string::npos);
    REQUIRE(text.find("version = 0.2.0\n") != std::string::npos);
    REQUIRE(text.find("root = .\n") != std::string::npos);
    REQUIRE(text.find("asset_database = .artnae/assets.artdb\n") != std::string::npos);
    REQUIRE(text.find("startup_scene = scenes/main.scene\n") != std::string::npos);

    Artnae::ProjectFileData loaded;
    REQUIRE(Artnae::ProjectFile::Load(projectPath, loaded, &error));
    REQUIRE(error.empty());
    REQUIRE(loaded.Settings == settings);
    REQUIRE(loaded.Root == std::filesystem::canonical(root));
    REQUIRE(loaded.FilePath == std::filesystem::canonical(projectPath));

    // A second save keeps the previous file as a .bak recovery copy.
    settings.Version = "0.3.0";
    REQUIRE(Artnae::ProjectFile::Save(projectPath, settings, &error));
    REQUIRE(error.empty());
    REQUIRE(std::filesystem::is_regular_file(std::filesystem::path{projectPath.string() + ".bak"}));
    REQUIRE(ReadText(std::filesystem::path{projectPath.string() + ".bak"}).find("version = 0.2.0") !=
        std::string::npos);
    REQUIRE(Artnae::ProjectFile::Load(projectPath, loaded, &error));
    REQUIRE(loaded.Settings.Version == "0.3.0");
    REQUIRE(loaded.Settings == settings);

    // Moving the whole project folder does not invalidate the .art file.
    const auto movedRoot = ProjectTestRoot("moved_roundtrip");
    std::error_code filesystemError;
    std::filesystem::remove_all(movedRoot, filesystemError);
    std::filesystem::rename(root, movedRoot);
    const auto movedProjectPath = movedRoot / fileName;
    REQUIRE(Artnae::ProjectFile::Load(movedProjectPath, loaded, &error));
    REQUIRE(error.empty());
    REQUIRE(loaded.Settings == settings);
    REQUIRE(loaded.Root == std::filesystem::canonical(movedRoot));
    REQUIRE(loaded.Settings.AssetDatabase.generic_string() == ".artnae/assets.artdb");

    std::filesystem::remove_all(movedRoot);
}

TEST_CASE("Project name validation and filename derivation follow creation rules")
{
    std::string error;
    for (const std::string_view valid : {"Infernal Halo", "Game_01", "A-B C9", "x"})
    {
        REQUIRE(Artnae::ProjectFile::ValidateProjectName(valid, &error));
        REQUIRE(error.empty());
    }
    for (const std::string_view invalid : {"", "bad/name", "bad:name", "dot.name", "tab\tname", "caf\xC3\xA9"})
    {
        REQUIRE_FALSE(Artnae::ProjectFile::ValidateProjectName(invalid, &error));
        REQUIRE_FALSE(error.empty());
    }

    REQUIRE(Artnae::ProjectFile::DeriveProjectFileName("Infernal Halo") == "Infernal-Halo.art");
    REQUIRE(Artnae::ProjectFile::DeriveProjectFileName("NoSpaces") == "NoSpaces.art");
    REQUIRE(Artnae::ProjectFile::DeriveProjectFileName("Two  Spaces") == "Two--Spaces.art");

    REQUIRE(Artnae::ProjectFile::ValidateProjectVersion("0.1.0", &error));
    REQUIRE(error.empty());
    REQUIRE_FALSE(Artnae::ProjectFile::ValidateProjectVersion("", &error));
    REQUIRE_FALSE(Artnae::ProjectFile::ValidateProjectVersion("1.0 beta", &error));
}

TEST_CASE("New project location validation requires an existing empty directory")
{
    const auto root = ProjectTestRoot("location");
    ResetDirectory(root);
    WriteText(root / "file.txt", "file");

    std::string error;
    REQUIRE_FALSE(Artnae::ProjectFile::ValidateNewProjectLocation({}, &error));
    REQUIRE_FALSE(error.empty());

    REQUIRE_FALSE(Artnae::ProjectFile::ValidateNewProjectLocation(root / "missing", &error));
    REQUIRE_FALSE(error.empty());

    REQUIRE_FALSE(Artnae::ProjectFile::ValidateNewProjectLocation(root / "file.txt", &error));
    REQUIRE(error.find("not a directory") != std::string::npos);

    REQUIRE_FALSE(Artnae::ProjectFile::ValidateNewProjectLocation(root, &error));
    REQUIRE(error.find("empty") != std::string::npos);

    const auto emptyDirectory = root / "new_project";
    std::filesystem::create_directories(emptyDirectory);
    REQUIRE(Artnae::ProjectFile::ValidateNewProjectLocation(emptyDirectory, &error));
    REQUIRE(error.empty());

    std::filesystem::remove_all(root);
}

TEST_CASE("Project file rejects malformed content and invalid paths without changing previous data")
{
    const auto root = ProjectTestRoot("invalid");
    ResetDirectory(root);
    const auto validText = ValidProjectText();

    Artnae::ProjectFileData sentinel;
    sentinel.Settings.Id = Artnae::AssetId::Generate();
    sentinel.Settings.Name = "Sentinel";
    sentinel.Root = root / "sentinel";
    const Artnae::ProjectFileData original = sentinel;

    const std::vector<std::pair<std::string, std::string>> invalidCases{
        {"empty", ""},
        {"bad_header", "not_artnae_project\n"},
        {"unsupported_version", "artnae_project 2\nid = " + sentinel.Settings.Id.ToString() +
            "\nname = X\nversion = 0.1.0\nroot = .\nasset_database = .artnae/assets.artdb\nstartup_scene =\n"},
        {"malformed_line", "artnae_project 1\nthis is not a key value line\n"},
        {"blank_line", "artnae_project 1\n\nid = " + sentinel.Settings.Id.ToString() + "\n"},
        {"missing_equals", "artnae_project 1\nid " + sentinel.Settings.Id.ToString() + "\n"},
        {"empty_key", "artnae_project 1\n = value\n"},
        {"unknown_key", validText + "extra = value\n"},
        {"duplicate_key", validText + "name = Duplicate\n"},
        {"missing_id", "artnae_project 1\nname = X\nversion = 0.1.0\nroot = .\n"
            "asset_database = .artnae/assets.artdb\nstartup_scene =\n"},
        {"missing_key", "artnae_project 1\nid = " + sentinel.Settings.Id.ToString() +
            "\nname = X\nversion = 0.1.0\nroot = .\nasset_database = .artnae/assets.artdb\n"},
        {"invalid_id", "artnae_project 1\nid = 00000000-0000-0000-0000-000000000000\n"
            "name = X\nversion = 0.1.0\nroot = .\nasset_database = .artnae/assets.artdb\nstartup_scene =\n"},
        {"invalid_id_text", "artnae_project 1\nid = not-a-uuid\n"
            "name = X\nversion = 0.1.0\nroot = .\nasset_database = .artnae/assets.artdb\nstartup_scene =\n"},
        {"invalid_name", "artnae_project 1\nid = " + sentinel.Settings.Id.ToString() +
            "\nname = Bad/Name\nversion = 0.1.0\nroot = .\nasset_database = .artnae/assets.artdb\nstartup_scene =\n"},
        {"bad_root", "artnae_project 1\nid = " + sentinel.Settings.Id.ToString() +
            "\nname = X\nversion = 0.1.0\nroot = subdir\nasset_database = .artnae/assets.artdb\nstartup_scene =\n"},
        {"invalid_version", "artnae_project 1\nid = " + sentinel.Settings.Id.ToString() +
            "\nname = X\nversion = 1 0\nroot = .\nasset_database = .artnae/assets.artdb\nstartup_scene =\n"},
        {"absolute_database", "artnae_project 1\nid = " + sentinel.Settings.Id.ToString() +
            "\nname = X\nversion = 0.1.0\nroot = .\nasset_database = " +
            (root / "outside.artdb").generic_string() + "\nstartup_scene =\n"},
        {"traversal_database", "artnae_project 1\nid = " + sentinel.Settings.Id.ToString() +
            "\nname = X\nversion = 0.1.0\nroot = .\nasset_database = ../outside.artdb\nstartup_scene =\n"},
        {"empty_database", "artnae_project 1\nid = " + sentinel.Settings.Id.ToString() +
            "\nname = X\nversion = 0.1.0\nroot = .\nasset_database =\nstartup_scene =\n"},
        {"absolute_scene", "artnae_project 1\nid = " + sentinel.Settings.Id.ToString() +
            "\nname = X\nversion = 0.1.0\nroot = .\nasset_database = .artnae/assets.artdb\nstartup_scene = " +
            (root / "main.scene").generic_string() + "\n"},
        {"traversal_scene", "artnae_project 1\nid = " + sentinel.Settings.Id.ToString() +
            "\nname = X\nversion = 0.1.0\nroot = .\nasset_database = .artnae/assets.artdb\n"
            "startup_scene = ../main.scene\n"}
    };

    for (const auto& [name, contents] : invalidCases)
    {
        const auto projectPath = root / (name + ".art");
        WriteText(projectPath, contents);
        std::string error;
        REQUIRE_FALSE(Artnae::ProjectFile::Load(projectPath, sentinel, &error));
        REQUIRE_FALSE(error.empty());
        REQUIRE(sentinel == original);
    }

    // Wrong extensions and missing files are rejected.
    WriteText(root / "wrong.txt", validText);
    std::string error;
    REQUIRE_FALSE(Artnae::ProjectFile::Load(root / "wrong.txt", sentinel, &error));
    REQUIRE(error.find(".art") != std::string::npos);
    REQUIRE_FALSE(Artnae::ProjectFile::Load(root / "missing.art", sentinel, &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE(sentinel == original);

    std::filesystem::remove_all(root);
}

TEST_CASE("Project file save rejects invalid settings and wrong extensions without replacing files")
{
    const auto root = ProjectTestRoot("save_validation");
    ResetDirectory(root);
    const auto projectPath = root / "Project.art";

    Artnae::ProjectSettings settings{
        .Id = Artnae::AssetId::Generate(),
        .Name = "Valid Project",
        .Version = "0.1.0"
    };
    std::string error;
    REQUIRE(Artnae::ProjectFile::Save(projectPath, settings, &error));
    REQUIRE(error.empty());
    const std::string originalText = ReadText(projectPath);

    Artnae::ProjectSettings invalid = settings;
    invalid.Name = "Invalid/Name";
    REQUIRE_FALSE(Artnae::ProjectFile::Save(projectPath, invalid, &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE(ReadText(projectPath) == originalText);

    invalid = settings;
    invalid.Id = Artnae::AssetId{};
    REQUIRE_FALSE(Artnae::ProjectFile::Save(projectPath, invalid, &error));
    REQUIRE_FALSE(error.empty());

    invalid = settings;
    invalid.AssetDatabase = "../outside.artdb";
    REQUIRE_FALSE(Artnae::ProjectFile::Save(projectPath, invalid, &error));
    REQUIRE_FALSE(error.empty());

    invalid = settings;
    invalid.StartupScene = root / "absolute.scene";
    REQUIRE_FALSE(Artnae::ProjectFile::Save(projectPath, invalid, &error));
    REQUIRE_FALSE(error.empty());

    REQUIRE_FALSE(Artnae::ProjectFile::Save(root / "wrong.txt", settings, &error));
    REQUIRE(error.find(".art") != std::string::npos);
    REQUIRE_FALSE(std::filesystem::exists(root / "wrong.txt"));

    std::filesystem::remove_all(root);
}
