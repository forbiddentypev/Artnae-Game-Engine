#include <Editor/Editor.h>
#include <Renderer/Renderer.h>
#include <UI/UI.h>
#include <Window/Window.h>

#include <catch2/catch_test_macros.hpp>
#include <imgui.h>

#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

TEST_CASE("OpenGL device loads material assets, draws, and releases resource dependencies")
{
    const char* display = std::getenv("DISPLAY");
    const char* waylandDisplay = std::getenv("WAYLAND_DISPLAY");
    const bool requireGraphics = std::getenv("ARTNAE_REQUIRE_GRAPHICS_TEST") != nullptr;
    if (!requireGraphics && (!display || !*display) && (!waylandDisplay || !*waylandDisplay))
        SKIP("No desktop display is available for the OpenGL resource smoke test.");

    Artnae::Window window;
    std::string error;
    if (!window.Create(Artnae::WindowProperties{
        .Title = "Artnae Graphics Test",
        .Width = 128,
        .Height = 128,
        .Resizable = false,
        .OpenGL = true
    }, &error)) {
        if (requireGraphics)
            FAIL("Could not create the test window: " + error);
        SKIP("Could not open a usable desktop display: " + error);
    }

    Artnae::Renderer renderer;
    REQUIRE(renderer.Create(window, &error));
    Artnae::UI::ImGuiLayer ui;
    REQUIRE(ui.Initialize(window, {}, &error));
    REQUIRE(ui.IsInitialized());
    Artnae::Scene scene;
    const auto sceneEntity = scene.CreateEntity();
    REQUIRE(scene.GetRegistry().IsAlive(sceneEntity));
    Artnae::Editor::Editor editor;
    editor.SetActiveScene(&scene);
    const std::filesystem::path projectDir =
        std::filesystem::temp_directory_path() / "artnae_graphics_project_tests";
    std::error_code projectError;
    std::filesystem::remove_all(projectDir, projectError);
    std::filesystem::create_directories(projectDir, projectError);
    REQUIRE(editor.CreateProject(projectDir, "Graphics Smoke Project", &error));
    REQUIRE(editor.GetActiveProject() != nullptr);
    REQUIRE(editor.GetAssetRegistry() != nullptr);
    editor.ShowProjectHub(true);
    REQUIRE(editor.IsProjectHubVisible());
    editor.GetProjectHub().SetCreateName("Graphics Hub Preview");
    {
        std::ofstream assetOut(projectDir / "assets/smoke.txt", std::ios::binary);
        assetOut << "smoke";
    }
    REQUIRE(editor.GetAssetRegistry()->Scan(&error));
    REQUIRE(editor.GetAssetRegistry()->Save(&error));
    REQUIRE(editor.SetPanelVisible("Viewport", false));
    REQUIRE(editor.SetPanelVisible("Viewport", true));
    REQUIRE_FALSE(editor.SetPanelVisible("Unknown Panel", true));

    constexpr Artnae::RenderColor white{1.0f, 1.0f, 1.0f, 1.0f};
    constexpr std::array<Artnae::RenderVertex, 3> vertices = {{
        {{-0.7f, -0.7f, 0.0f}, white, {0.0f, 0.0f}},
        {{ 0.7f, -0.7f, 0.0f}, white, {1.0f, 0.0f}},
        {{ 0.0f,  0.7f, 0.0f}, white, {0.5f, 1.0f}}
    }};
    constexpr std::array<std::uint32_t, 3> indices{0, 1, 2};
    Artnae::MeshHandle mesh;
    REQUIRE(renderer.CreateMesh(vertices, indices, mesh, &error));

    const std::filesystem::path assets{ARTNAE_TEST_ASSET_DIR};
    Artnae::MaterialHandle fileMaterial;
    REQUIRE(renderer.CreateMaterialFromFile(assets / "materials/checker.artmat", fileMaterial, &error));

    Artnae::ShaderHandle shader;
    REQUIRE(renderer.CreateShaderFromFiles(
        assets / "shaders/mesh.vert", assets / "shaders/mesh.frag", shader, &error));
    Artnae::TextureHandle texture;
    REQUIRE(renderer.CreateTextureFromFile(assets / "textures/checker.ppm", texture, &error));
    Artnae::MaterialHandle sharedMaterial;
    REQUIRE(renderer.CreateMaterial(
        Artnae::MaterialDescription{shader, white, texture}, sharedMaterial, &error));

    REQUIRE_FALSE(renderer.DestroyShader(shader, &error));
    REQUIRE_FALSE(renderer.DestroyTexture(texture, &error));
    REQUIRE(renderer.BeginFrame({0.02f, 0.03f, 0.05f, 1.0f}));
    REQUIRE(renderer.DrawMesh(mesh, fileMaterial, Artnae::Math::Matrix4{1.0f},
        Artnae::Math::Matrix4{1.0f}, Artnae::Math::Matrix4{1.0f}));
    REQUIRE(renderer.DrawMesh(mesh, sharedMaterial, Artnae::Math::Matrix4{1.0f},
        Artnae::Math::Matrix4{1.0f}, Artnae::Math::Matrix4{1.0f}));
    REQUIRE(ui.BeginFrame());
    editor.PrepareFrame(ui);
    ImGui::Begin("UI smoke test");
    ImGui::TextUnformatted("Artnae UI is rendering through ImGui.");
    ImGui::End();
    editor.Render(ui);
    REQUIRE(ui.EndFrame());
    REQUIRE(renderer.EndFrame());
    editor.ShowProjectHub(false);

    // CodeEditorPanel multi-file, duplicate-open, save, unsaved-warning, and ImGui render verification
    const std::filesystem::path codeTestDir =
        std::filesystem::temp_directory_path() / "artnae_code_editor_tests";
    std::error_code fsError;
    std::filesystem::remove_all(codeTestDir, fsError);
    std::filesystem::create_directories(codeTestDir, fsError);

    const std::filesystem::path headerPath = codeTestDir / "Player.h";
    const std::filesystem::path sourcePath = codeTestDir / "Player.cpp";
    {
        std::ofstream hOut(headerPath, std::ios::binary);
        hOut << "#pragma once\nclass Player { public: void Move(float dt); };\n";
        std::ofstream cOut(sourcePath, std::ios::binary);
        cOut << "#include \"Player.h\"\nvoid Player::Move(float dt) {}\n";
    }

    auto& codeEditor = editor.GetCodeEditorPanel();
    REQUIRE_FALSE(codeEditor.OpenSource(codeTestDir / "Missing.cpp"));
    REQUIRE_FALSE(codeEditor.OpenSource(assets / "materials/checker.artmat", &error));
    REQUIRE_FALSE(error.empty());

    REQUIRE(codeEditor.OpenSource(headerPath, &error));
    REQUIRE(error.empty());
    REQUIRE(codeEditor.OpenSource(sourcePath, &error));
    REQUIRE(codeEditor.GetOpenDocumentCount() == 2);

    // Re-opening an already open file must activate it rather than creating a duplicate.
    REQUIRE(codeEditor.OpenSource(headerPath, &error));
    REQUIRE(codeEditor.GetOpenDocumentCount() == 2);
    REQUIRE(codeEditor.GetActivePath() == std::filesystem::weakly_canonical(headerPath));

    auto* doc = codeEditor.GetDocument(headerPath);
    REQUIRE(doc != nullptr);
    const std::string updatedHeader = "#pragma once\nclass Player {\npublic:\n    void Move(float dt);\n};\n";
    doc->EditBuffer.assign(updatedHeader.begin(), updatedHeader.end());
    doc->EditBuffer.push_back('\0');
    doc->EditBuffer.resize(4096, '\0');

    // Render with active open code editor windows (including dockable C++ syntax view)
    REQUIRE(renderer.BeginFrame({0.02f, 0.03f, 0.05f, 1.0f}));
    REQUIRE(ui.BeginFrame());
    editor.PrepareFrame(ui);
    editor.Render(ui);
    REQUIRE(ui.EndFrame());
    REQUIRE(renderer.EndFrame());

    REQUIRE(doc->Unsaved);
    REQUIRE_FALSE(codeEditor.CloseDocument(headerPath, false, &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE(codeEditor.GetOpenDocumentCount() == 2);

    REQUIRE(codeEditor.SaveDocument(headerPath, &error));
    REQUIRE_FALSE(doc->Unsaved);
    {
        std::ifstream verifyStream(headerPath, std::ios::binary);
        std::string diskContents((std::istreambuf_iterator<char>(verifyStream)), std::istreambuf_iterator<char>());
        REQUIRE(diskContents == updatedHeader);
    }

    REQUIRE(codeEditor.OpenAtLocation(sourcePath, 2, 6, &error));
    auto* cppDoc = codeEditor.GetDocument(sourcePath);
    REQUIRE(cppDoc != nullptr);
    REQUIRE(cppDoc->PendingGotoLine == 2);
    REQUIRE(cppDoc->PendingGotoColumn == 6);

    REQUIRE(codeEditor.CloseDocument(headerPath, false, &error));
    REQUIRE(codeEditor.CloseDocument(sourcePath, true, &error));
    REQUIRE(codeEditor.GetOpenDocumentCount() == 0);
    std::filesystem::remove_all(codeTestDir, fsError);
    std::filesystem::remove_all(projectDir, fsError);

    renderer.DestroyMaterial(fileMaterial);
    renderer.DestroyMaterial(sharedMaterial);
    REQUIRE(renderer.DestroyShader(shader, &error));
    REQUIRE(renderer.DestroyTexture(texture, &error));
    renderer.DestroyMesh(mesh);
    ui.Shutdown();
    REQUIRE_FALSE(ui.IsInitialized());
}
