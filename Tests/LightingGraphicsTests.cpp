#include <Editor/ViewportController.h>
#include <Editor/ViewportRenderer.h>
#include <Renderer/Renderer.h>
#include <Scene/Scene.h>

#include <catch2/catch_test_macros.hpp>
#include <glad/gl.h>

#include <array>
#include <cstdlib>
#include <filesystem>
#include <string>

namespace
{
    std::array<unsigned char, 4> ReadColor(const Artnae::RenderTargetView& view, int x, int y)
    {
        std::array<unsigned char, 4> pixel{};
        GLint previous = 0;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &previous);
        GLuint framebuffer = 0;
        glGenFramebuffers(1, &framebuffer);
        glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
            static_cast<GLuint>(view.Texture), 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE)
            glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel.data());
        glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(previous));
        glDeleteFramebuffers(1, &framebuffer);
        return pixel;
    }

    void RequireDisplay()
    {
        if (!std::getenv("ARTNAE_REQUIRE_GRAPHICS_TEST") && !std::getenv("DISPLAY") &&
            !std::getenv("WAYLAND_DISPLAY"))
            SKIP("No display available for lighting graphics tests.");
    }

    constexpr Artnae::RenderColor White{1, 1, 1, 1};
    constexpr std::array<std::uint32_t, 6> Indices{0, 1, 2, 0, 2, 3};
}

TEST_CASE("Shadow targets and optional lighting preserve texture bindings")
{
    using namespace Artnae;
    RequireDisplay();
    Window window;
    Renderer renderer;
    std::string error;
    REQUIRE(window.Create(WindowProperties{"Lighting test", 160, 120, false, true}, &error));
    REQUIRE(renderer.Create(window, &error));

    RenderTargetHandle shadow, color;
    RenderTargetView shadowView, colorView;
    REQUIRE_FALSE(renderer.CreateShadowMap(0, 16, shadow, &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE(renderer.CreateShadowMap(64, 64, shadow, &error));
    REQUIRE(renderer.GetShadowMapView(shadow, shadowView));
    REQUIRE_FALSE(renderer.GetRenderTargetView(shadow, colorView));
    REQUIRE(renderer.CreateRenderTarget(64, 64, color, &error));
    REQUIRE(renderer.GetRenderTargetView(color, colorView));
    REQUIRE_FALSE(renderer.GetShadowMapView(color, shadowView));
    REQUIRE(renderer.GetShadowMapView(shadow, shadowView));
    REQUIRE(renderer.ResizeRenderTarget(shadow, 96, 96, &error));
    REQUIRE(renderer.GetShadowMapView(shadow, shadowView));
    REQUIRE(shadowView.Width == 96);

    constexpr std::array<RenderVertex, 4> vertices{{
        {{-1,-1,0},White,{0,0}}, {{1,-1,0},White,{1,0}},
        {{1,1,0},White,{1,1}}, {{-1,1,0},White,{0,1}}
    }};
    MeshHandle mesh;
    REQUIRE(renderer.CreateMesh(vertices, Indices, mesh, &error));
    constexpr const char* vertex = R"glsl(
#version 330 core
layout(location=0) in vec3 p;
uniform mat4 u_Model, u_View, u_Projection;
void main() { gl_Position = u_Projection * u_View * u_Model * vec4(p, 1); }
)glsl";
    constexpr const char* fragment = R"glsl(
#version 330 core
uniform sampler2D u_Texture, u_ShadowMap;
uniform bool u_HasShadowMap;
uniform vec3 u_AmbientColor, u_DirectionalLightColor, u_DirectionalLightDirection;
out vec4 color;
void main() {
    float base = texture(u_Texture, vec2(0.25)).r;
    float depth = u_HasShadowMap ? texture(u_ShadowMap, vec2(0.5)).r : 0.0;
    color = vec4(base, depth, u_AmbientColor.x + u_DirectionalLightColor.x *
        max(-u_DirectionalLightDirection.y, 0.0), 1);
}
)glsl";
    ShaderHandle shader;
    TextureHandle texture;
    MaterialHandle material;
    constexpr const char* invalidFragment = R"glsl(
#version 330 core
uniform float u_AmbientColor;
out vec4 color;
void main() { color = vec4(u_AmbientColor); }
)glsl";
    REQUIRE_FALSE(renderer.CreateShader(vertex, invalidFragment, shader, &error));
    REQUIRE(error.find("u_AmbientColor") != std::string::npos);
    REQUIRE(renderer.CreateShader(vertex, fragment, shader, &error));
    const std::filesystem::path assets{ARTNAE_TEST_ASSET_DIR};
    REQUIRE(renderer.CreateTextureFromFile(assets / "textures/checker.ppm", texture, &error));
    REQUIRE(renderer.CreateMaterial({shader, White, texture}, material, &error));
    Scene scene;
    const Entity entity = scene.CreateEntity();
    auto& component = scene.GetRegistry().Emplace<MeshRenderer>(entity);
    component.Mesh = mesh;
    component.Material = material;
    const Math::Matrix4 identity{1.0f};
    REQUIRE(renderer.DrawDirectionalShadows(shadow, scene, identity, identity));
    REQUIRE(renderer.BeginRenderTarget(color, {}));
    REQUIRE_FALSE(renderer.DrawDirectionalShadows(shadow, scene, identity, identity));
    SceneDrawSettings lighting;
    lighting.Enabled = true;
    lighting.AmbientColor = Math::Vector3{0.1f};
    lighting.DirectionalDirection = {0,-1,0};
    lighting.DirectionalColor = Math::Vector3{0.4f};
    lighting.ShadowMap = shadow;
    REQUIRE(renderer.DrawScene(scene, identity, identity, lighting) == 1);
    REQUIRE(renderer.EndRenderTarget());
    const auto lit = ReadColor(colorView, 32, 32);
    REQUIRE(lit[1] >= 125);
    REQUIRE(lit[1] <= 130);
    REQUIRE(lit[2] >= 125);
    REQUIRE(lit[2] <= 130);
    REQUIRE(renderer.BeginRenderTarget(color, {}));
    REQUIRE(renderer.DrawScene(scene, identity, identity) == 1);
    REQUIRE(renderer.EndRenderTarget());
    const auto unlit = ReadColor(colorView, 32, 32);
    REQUIRE(unlit[0] == lit[0]);
    REQUIRE(unlit[1] == 0);
    REQUIRE(unlit[2] == 255);
    component.CastShadows = false;
    REQUIRE(renderer.DrawDirectionalShadows(shadow, scene, identity, identity));
    REQUIRE(renderer.BeginRenderTarget(color, {}));
    REQUIRE(renderer.DrawScene(scene, identity, identity, lighting) == 1);
    REQUIRE(renderer.EndRenderTarget());
    const auto cleared = ReadColor(colorView, 32, 32);
    REQUIRE(cleared[1] == 255);
    REQUIRE(glGetError() == GL_NO_ERROR);
    renderer.DestroyRenderTarget(color);
    renderer.DestroyRenderTarget(shadow);
}

TEST_CASE("Viewport ground receives directional shadows from enabled casters")
{
    using namespace Artnae;
    namespace Ed = Artnae::Editor;
    RequireDisplay();
    Window window;
    Renderer renderer;
    std::string error;
    REQUIRE(window.Create(WindowProperties{"Ground shadow test", 480, 360, false, true}, &error));
    REQUIRE(renderer.Create(window, &error));
    RenderTargetHandle target;
    RenderTargetView view;
    REQUIRE(renderer.CreateRenderTarget(480, 360, target, &error));
    REQUIRE(renderer.GetRenderTargetView(target, view));
    Ed::ViewportEnvironmentSettings settings;
    settings.GroundColor = {0.8f, 0.8f, 0.8f, 1};
    settings.SunDirection = {1,-1,0};
    settings.SunColor = Math::Vector3{0.9f};
    settings.AmbientColor = Math::Vector3{0.1f};
    settings.ShadowMapSize = 1024;
    settings.ShadowExtent = 10;
    settings.GridMinorColor.A = settings.GridMajorColor.A = 0;
    settings.AxisXColor.A = settings.AxisZColor.A = 0;
    Ed::ViewportRenderer viewport;
    REQUIRE(viewport.Initialize(renderer, settings, &error));
    Ed::ViewportController controller;
    auto& camera = controller.GetCamera();
    camera.SetViewportSize(480, 360);
    camera.Focus({0,0,-3}, 3);
    camera.Orbit(0, -0.65f);
    Math::Vector2 screen;
    REQUIRE(camera.WorldToScreen({0.2f, 0, -3.2f}, screen));
    REQUIRE(screen.x >= 0);
    REQUIRE(screen.y >= 0);
    REQUIRE(screen.x < 480);
    REQUIRE(screen.y < 360);

    constexpr std::array<RenderVertex, 4> vertices{{
        {{-0.6f,0,-0.6f},White,{}}, {{0.6f,0,-0.6f},White,{}},
        {{0.6f,0,0.6f},White,{}}, {{-0.6f,0,0.6f},White,{}}
    }};
    MeshHandle mesh;
    REQUIRE(renderer.CreateMesh(vertices, Indices, mesh, &error));
    constexpr const char* vertex = R"glsl(
#version 330 core
layout(location=0) in vec3 p;
uniform mat4 u_Model, u_View, u_Projection;
void main() { gl_Position = u_Projection * u_View * u_Model * vec4(p, 1); }
)glsl";
    constexpr const char* fragment = R"glsl(
#version 330 core
out vec4 color;
void main() { color = vec4(1,0,0,1); }
)glsl";
    ShaderHandle shader;
    MaterialHandle material;
    REQUIRE(renderer.CreateShader(vertex, fragment, shader, &error));
    REQUIRE(renderer.CreateMaterial({shader, White, {}}, material, &error));
    Scene scene;
    const Entity entity = scene.CreateEntity();
    auto& transform = scene.GetRegistry().Get<Transform>(entity);
    transform.Position = {-1,1,-3.2f};
    auto& caster = scene.GetRegistry().Emplace<MeshRenderer>(entity);
    caster.Mesh = mesh;
    caster.Material = material;
    auto sample = [&]() {
        REQUIRE(viewport.Render(renderer, target, &scene, controller, &error));
        REQUIRE(glGetError() == GL_NO_ERROR);
        return ReadColor(view, static_cast<int>(screen.x), 359 - static_cast<int>(screen.y));
    };
    const auto shadowed = sample();
    transform.Position.x = -4;
    const auto moved = sample();
    REQUIRE(moved[0] > shadowed[0] + 40);
    transform.Position.x = -1;
    caster.CastShadows = false;
    const auto disabled = sample();
    REQUIRE(disabled[0] == moved[0]);
    viewport.Shutdown(renderer);
    renderer.DestroyRenderTarget(target);
}
