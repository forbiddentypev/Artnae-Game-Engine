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
#include <string>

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
    REQUIRE(editor.SetProjectRoot(ARTNAE_TEST_ASSET_DIR, &error));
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
    ImGui::Begin("UI smoke test");
    ImGui::TextUnformatted("Artnae UI is rendering through ImGui.");
    ImGui::End();
    editor.Render(ui);
    REQUIRE(ui.EndFrame());
    REQUIRE(renderer.EndFrame());

    renderer.DestroyMaterial(fileMaterial);
    renderer.DestroyMaterial(sharedMaterial);
    REQUIRE(renderer.DestroyShader(shader, &error));
    REQUIRE(renderer.DestroyTexture(texture, &error));
    renderer.DestroyMesh(mesh);
    ui.Shutdown();
    REQUIRE_FALSE(ui.IsInitialized());
}
