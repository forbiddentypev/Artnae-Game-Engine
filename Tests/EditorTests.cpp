#include <Editor/Editor.h>
#include <Project/Project.h>
#include <Scripting/Scripting.h>

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace
{
    std::filesystem::path EditorTestRoot(const char* name)
    {
        return std::filesystem::temp_directory_path() / (std::string{"artnae_editor_tests_"} + name);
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

    bool ContainsMessageContaining(
        const std::vector<std::string>& messages,
        std::string_view needle)
    {
        return std::any_of(messages.begin(), messages.end(), [needle](const std::string& message) {
            return message.find(needle) != std::string::npos;
        });
    }
}

TEST_CASE("Editor transient project root uses the asset registry without creating project files")
{
    const auto root = EditorTestRoot("transient");
    ResetDirectory(root);
    WriteText(root / "assets/hero.txt", "hero");

    Artnae::Editor::Editor editor;
    REQUIRE_FALSE(editor.HasActiveProject());
    REQUIRE_FALSE(editor.IsTransientProjectRoot());
    REQUIRE(editor.GetAssetRegistry() == nullptr);

    std::string error;
    REQUIRE(editor.SetProjectRoot(root, &error));
    REQUIRE(error.empty());
    REQUIRE(editor.IsTransientProjectRoot());
    REQUIRE_FALSE(editor.HasActiveProject());
    REQUIRE(editor.GetActiveProject() == nullptr);
    REQUIRE(editor.GetProjectRoot() == std::filesystem::canonical(root));
    REQUIRE(editor.GetAssetRegistry() != nullptr);
    REQUIRE(editor.GetAssetRegistry()->GetRecords().size() == 1);
    REQUIRE(editor.GetAssetRegistry()->FindByPath("assets/hero.txt") != nullptr);
    REQUIRE_FALSE(std::filesystem::exists(root / ".artnae"));
    REQUIRE_FALSE(std::filesystem::exists(root / "hero.art"));

    // Invalid roots fail without replacing the active transient registry.
    REQUIRE_FALSE(editor.SetProjectRoot(EditorTestRoot("transient_missing"), &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE(editor.GetProjectRoot() == std::filesystem::canonical(root));

    REQUIRE(editor.SetProjectRoot({}, &error));
    REQUIRE(error.empty());
    REQUIRE_FALSE(editor.IsTransientProjectRoot());
    REQUIRE(editor.GetAssetRegistry() == nullptr);

    std::filesystem::remove_all(root);
}

TEST_CASE("Editor creates, opens, and imports projects and logs dependency warnings")
{
    const auto createRoot = EditorTestRoot("create");
    ResetDirectory(createRoot);

    Artnae::Editor::Editor editor;
    std::string error;
    REQUIRE(editor.CreateProject(createRoot, "Editor Created", &error));
    REQUIRE(error.empty());
    REQUIRE(editor.HasActiveProject());
    REQUIRE_FALSE(editor.IsTransientProjectRoot());
    REQUIRE(editor.GetActiveProject() != nullptr);
    REQUIRE(editor.GetActiveProject()->GetProjectFilePath() ==
        std::filesystem::canonical(createRoot) / "Editor-Created.art");
    REQUIRE(editor.GetAssetRegistry() == &editor.GetActiveProject()->GetAssetRegistry());
    REQUIRE(editor.GetProjectRoot() == std::filesystem::canonical(createRoot));
    REQUIRE(ContainsMessageContaining(editor.GetConsoleMessages(), "Created project: Editor Created"));

    const auto importRoot = EditorTestRoot("import");
    ResetDirectory(importRoot);
    WriteText(importRoot / "materials/broken.artmat",
        "vertex = ../shaders/missing.vert\n"
        "fragment = ../shaders/missing.frag\n");
    WriteText(importRoot / "scripts/player.cpp", "int main() { return 0; }\n");

    REQUIRE(editor.ImportFolder(importRoot, "Imported Editor", &error));
    REQUIRE(error.empty());
    REQUIRE(editor.HasActiveProject());
    REQUIRE(editor.GetActiveProject()->GetSettings().Name == "Imported Editor");
    REQUIRE(editor.GetActiveProject()->GetRoot() == std::filesystem::canonical(importRoot));
    REQUIRE(ContainsMessageContaining(editor.GetConsoleMessages(), "Imported project folder:"));
    REQUIRE(ContainsMessageContaining(editor.GetConsoleMessages(), "Missing dependency:"));

    // Failed opens preserve the active project.
    const auto badProject = EditorTestRoot("bad.art");
    WriteText(badProject, "not_a_project 1\n");
    REQUIRE_FALSE(editor.OpenProject(badProject, &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE(editor.GetActiveProject() != nullptr);
    REQUIRE(editor.GetActiveProject()->GetSettings().Name == "Imported Editor");

    REQUIRE(editor.OpenProject(importRoot / "Imported-Editor.art", &error));
    REQUIRE(error.empty());
    REQUIRE(editor.GetActiveProject()->GetSettings().Name == "Imported Editor");
    REQUIRE(ContainsMessageContaining(editor.GetConsoleMessages(), "Opened project: Imported Editor"));

    editor.CloseProject();
    REQUIRE_FALSE(editor.HasActiveProject());
    REQUIRE(editor.GetAssetRegistry() == nullptr);

    std::filesystem::remove_all(createRoot);
    std::filesystem::remove_all(importRoot);
    std::filesystem::remove(badProject);
}

TEST_CASE("CodeEditorPanel rekeys moved documents and warns about external rewrites")
{
    const auto root = EditorTestRoot("code_editor");
    ResetDirectory(root);
    WriteText(root / "Player.cpp", "int value = 1;\n");

    Artnae::Editor::CodeEditorPanel codeEditor;
    std::string error;
    REQUIRE(codeEditor.OpenSource(root / "Player.cpp", &error));
    auto* document = codeEditor.GetDocument(root / "Player.cpp");
    REQUIRE(document != nullptr);
    const std::string edited = "int value = 2;\n";
    document->EditBuffer.assign(edited.begin(), edited.end());
    document->EditBuffer.push_back('\0');
    document->EditBuffer.resize(4096, '\0');
    document->Unsaved = true;
    document->Text = edited;

    // Simulate the filesystem move performed by the asset registry before re-keying.
    const auto movedPath = root / "Renamed.cpp";
    std::filesystem::rename(root / "Player.cpp", movedPath);
    REQUIRE(codeEditor.HandlePathMoved(root / "Player.cpp", movedPath, &error));
    REQUIRE(error.empty());
    REQUIRE(codeEditor.GetDocument(root / "Player.cpp") == nullptr);
    REQUIRE(codeEditor.GetDocument(movedPath) != nullptr);
    REQUIRE(codeEditor.GetActivePath() == std::filesystem::weakly_canonical(movedPath));
    REQUIRE(codeEditor.GetOpenDocumentCount() == 1);
    REQUIRE(codeEditor.GetDocument(movedPath)->Unsaved);
    REQUIRE(codeEditor.SaveDocument(movedPath, &error));
    REQUIRE(ReadText(movedPath) == edited);

    // External rewrite is reported and can be reloaded from disk.
    WriteText(movedPath, "int value = 99;\n");
    REQUIRE(codeEditor.RefreshExternalChanges());
    document = codeEditor.GetDocument(movedPath);
    REQUIRE(document != nullptr);
    REQUIRE_FALSE(document->ExternalWarning.empty());
    REQUIRE(codeEditor.ReloadDocument(movedPath, &error));
    REQUIRE(error.empty());
    document = codeEditor.GetDocument(movedPath);
    REQUIRE(document->ExternalWarning.empty());
    REQUIRE(document->Text == "int value = 99;\n");
    REQUIRE(document->DiskText == "int value = 99;\n");
    REQUIRE_FALSE(document->Unsaved);

    // Removing an open file also raises a warning.
    std::filesystem::remove(movedPath);
    REQUIRE(codeEditor.RefreshExternalChanges());
    REQUIRE_FALSE(codeEditor.GetDocument(movedPath)->ExternalWarning.empty());

    std::filesystem::remove_all(root);
}

TEST_CASE("ProjectHub submits create, open, and import flows with inline validation errors")
{
    const auto base = EditorTestRoot("project_hub");
    ResetDirectory(base);
    const auto createLocation = base / "new_project";
    std::filesystem::create_directories(createLocation);

    Artnae::Editor::Editor editor;
    auto& hub = editor.GetProjectHub();
    REQUIRE_FALSE(hub.IsVisible());
    REQUIRE(hub.GetActiveTab() == Artnae::Editor::ProjectHubTab::Create);

    hub.ShowCreateTab();
    hub.SetVisible(true);
    hub.SetCreateName("Spaces Project");
    hub.SetCreateLocation(createLocation);
    std::string error;
    REQUIRE(hub.SubmitCreate(editor, &error));
    REQUIRE(error.empty());
    REQUIRE_FALSE(hub.IsVisible());
    REQUIRE(editor.GetActiveProject() != nullptr);
    REQUIRE(editor.GetActiveProject()->GetSettings().Name == "Spaces Project");
    REQUIRE(std::filesystem::is_regular_file(createLocation / "Spaces-Project.art"));

    // Invalid create keeps the previous project active and reports an inline error.
    const auto otherLocation = base / "other_location";
    std::filesystem::create_directories(otherLocation);
    hub.SetVisible(true);
    hub.SetCreateName("Bad/Name");
    hub.SetCreateLocation(otherLocation);
    REQUIRE_FALSE(hub.SubmitCreate(editor, &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE_FALSE(hub.GetCreateError().empty());
    REQUIRE(hub.IsVisible());
    REQUIRE(editor.GetActiveProject()->GetSettings().Name == "Spaces Project");
    REQUIRE_FALSE(std::filesystem::exists(otherLocation / "Bad"));

    hub.ShowOpenTab();
    hub.SetOpenProjectPath(createLocation / "Spaces-Project.art");
    REQUIRE(hub.SubmitOpen(editor, &error));
    REQUIRE(error.empty());
    REQUIRE_FALSE(hub.IsVisible());
    REQUIRE(editor.GetActiveProject()->GetRoot() == std::filesystem::canonical(createLocation));

    const auto badProject = base / "bad.art";
    WriteText(badProject, "not_a_project 1\n");
    hub.SetVisible(true);
    hub.SetOpenProjectPath(badProject);
    REQUIRE_FALSE(hub.SubmitOpen(editor, &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE_FALSE(hub.GetOpenError().empty());
    REQUIRE(hub.IsVisible());
    REQUIRE(editor.GetActiveProject()->GetRoot() == std::filesystem::canonical(createLocation));

    const auto importFolder = base / "existing_project";
    ResetDirectory(importFolder);
    WriteText(importFolder / "notes.txt", "keep these bytes");
    hub.ShowImportTab();
    hub.SetImportFolder(importFolder);
    hub.SetImportName("");
    REQUIRE(hub.SubmitImport(editor, &error));
    REQUIRE(error.empty());
    REQUIRE_FALSE(hub.IsVisible());
    REQUIRE(editor.GetActiveProject() != nullptr);
    REQUIRE(editor.GetActiveProject()->GetSettings().Name == "existing_project");
    REQUIRE(editor.GetActiveProject()->GetRoot() == std::filesystem::canonical(importFolder));
    REQUIRE(ReadText(importFolder / "notes.txt") == "keep these bytes");
    REQUIRE(std::filesystem::is_regular_file(importFolder / "existing_project.art"));
    REQUIRE_FALSE(std::filesystem::exists(importFolder / "assets"));

    hub.SetVisible(true);
    hub.SetImportFolder(base / "missing_folder");
    hub.SetImportName("Missing");
    REQUIRE_FALSE(hub.SubmitImport(editor, &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE_FALSE(hub.GetImportError().empty());
    REQUIRE(hub.IsVisible());
    REQUIRE(editor.GetActiveProject()->GetSettings().Name == "existing_project");

    editor.ShowProjectHub(false);
    REQUIRE_FALSE(editor.IsProjectHubVisible());

    std::filesystem::remove_all(base);
}

TEST_CASE("ScriptEngine build refuses projects without CMakeLists instead of walking up")
{
    const auto workspace = EditorTestRoot("build_guard");
    ResetDirectory(workspace);
    const auto parent = workspace / "workspace";
    const auto project = parent / "child_project";
    std::filesystem::create_directories(project);
    WriteText(parent / "CMakeLists.txt", "cmake_minimum_required(VERSION 3.20)\nproject(ShouldNotBuild)\n");

    Artnae::Scripting::ScriptEngine engine(project);
    const auto result = engine.BuildCurrentProject();
    REQUIRE_FALSE(result.Success);
    REQUIRE(result.Output.find("CMakeLists.txt") != std::string::npos);
    REQUIRE_FALSE(std::filesystem::exists(project / "build"));

    std::filesystem::remove_all(workspace);
}
