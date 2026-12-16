#include <Renderer/Renderer.h>
#include <Window/Window.h>

#include <catch2/catch_test_macros.hpp>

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
    REQUIRE(renderer.EndFrame());

    renderer.DestroyMaterial(fileMaterial);
    renderer.DestroyMaterial(sharedMaterial);
    REQUIRE(renderer.DestroyShader(shader, &error));
    REQUIRE(renderer.DestroyTexture(texture, &error));
    renderer.DestroyMesh(mesh);
}
