#include <Editor/PrimitiveAssets.h>
#include <Editor/ViewportController.h>
#include <Editor/ViewportRenderer.h>
#include <Renderer/Renderer.h>
#include <Scene/Scene.h>

#include <catch2/catch_test_macros.hpp>
#include <glad/gl.h>
#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <string>

namespace
{
    std::array<unsigned char, 4> ReadColor(const Mofai::RenderTargetView& view, int x, int y)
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
        if (!std::getenv("MF_REQUIRE_GRAPHICS_TEST") && !std::getenv("DISPLAY") &&
            !std::getenv("WAYLAND_DISPLAY"))
            SKIP("No display available for lighting graphics tests.");
    }

    constexpr Mofai::RenderColor White{1, 1, 1, 1};
    constexpr std::array<std::uint32_t, 6> Indices{0, 1, 2, 0, 2, 3};
}

TEST_CASE("Shadow targets and optional lighting preserve texture bindings")
{
    using namespace Mofai;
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
    constexpr const char* invalidBiasFragment = R"glsl(
#version 330 core
uniform vec2 u_ShadowBias;
out vec4 color;
void main() { color = vec4(u_ShadowBias, 0.0, 1.0); }
)glsl";
    REQUIRE_FALSE(renderer.CreateShader(vertex, invalidBiasFragment, shader, &error));
    REQUIRE(error.find("u_ShadowBias") != std::string::npos);
    constexpr const char* invalidStrengthFragment = R"glsl(
#version 330 core
uniform int u_ShadowStrength;
out vec4 color;
void main() { color = vec4(float(u_ShadowStrength)); }
)glsl";
    REQUIRE_FALSE(renderer.CreateShader(vertex, invalidStrengthFragment, shader, &error));
    REQUIRE(error.find("u_ShadowStrength") != std::string::npos);
    REQUIRE(renderer.CreateShader(vertex, fragment, shader, &error));
    const std::filesystem::path assets{MF_TEST_ASSET_DIR};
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
    using namespace Mofai;
    namespace Ed = Mofai::Editor;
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

TEST_CASE("Renderer::PostProcess applies exposure, tone mapping, saturation, and vignette")
{
    using namespace Mofai;
    RequireDisplay();
    Window window;
    Renderer renderer;
    std::string error;
    REQUIRE(window.Create(WindowProperties{"Post-process test", 128, 128, false, true}, &error));
    REQUIRE(renderer.Create(window, &error));

    RenderTargetHandle source, destination, shadow;
    RenderTargetView sourceView, destinationView;
    REQUIRE(renderer.CreateRenderTarget(64, 64, source, &error));
    REQUIRE(renderer.CreateRenderTarget(64, 64, destination, &error));
    REQUIRE(renderer.CreateShadowMap(64, 64, shadow, &error));
    REQUIRE(renderer.GetRenderTargetView(source, sourceView));
    REQUIRE(renderer.GetRenderTargetView(destination, destinationView));

    auto clearSource = [&](RenderColor color) {
        REQUIRE(renderer.BeginRenderTarget(source, color));
        REQUIRE(renderer.EndRenderTarget());
    };
    auto readDestination = [&]() {
        return ReadColor(destinationView, 32, 32);
    };
    auto nearByte = [](unsigned char actual, int expected, int tolerance = 3) {
        return std::abs(static_cast<int>(actual) - expected) <= tolerance;
    };

    clearSource({0.25f, 0.5f, 0.75f, 1.0f});
    PostProcessSettings settings;
    settings.ToneMapping = ToneMappingMode::None;
    settings.Gamma = 1.0f;
    settings.Exposure = 1.0f;
    REQUIRE(settings.IsValid());
    std::string postError;
    REQUIRE(renderer.PostProcess(source, destination, settings, &postError));
    const auto identity = readDestination();
    REQUIRE(nearByte(identity[0], 64));
    REQUIRE(nearByte(identity[1], 128));
    REQUIRE(nearByte(identity[2], 191));

    settings.Exposure = 0.5f;
    REQUIRE(renderer.PostProcess(source, destination, settings, &postError));
    const auto darkened = readDestination();
    REQUIRE(nearByte(darkened[0], 32));
    REQUIRE(nearByte(darkened[1], 64));
    REQUIRE(nearByte(darkened[2], 96));

    settings = {};
    settings.ToneMapping = ToneMappingMode::None;
    settings.Gamma = 1.0f;
    settings.Saturation = 0.0f;
    REQUIRE(renderer.PostProcess(source, destination, settings, &postError));
    const auto grayscale = readDestination();
    REQUIRE(std::abs(static_cast<int>(grayscale[0]) - static_cast<int>(grayscale[1])) <= 2);
    REQUIRE(std::abs(static_cast<int>(grayscale[1]) - static_cast<int>(grayscale[2])) <= 2);
    REQUIRE(grayscale[0] > 110);
    REQUIRE(grayscale[0] < 130);

    settings = {};
    settings.ToneMapping = ToneMappingMode::None;
    settings.Gamma = 1.0f;
    settings.VignetteStrength = 0.8f;
    REQUIRE(renderer.PostProcess(source, destination, settings, &postError));
    const auto vignetteCenter = ReadColor(destinationView, 32, 32);
    const auto vignetteCorner = ReadColor(destinationView, 1, 1);
    REQUIRE(static_cast<int>(vignetteCenter[0]) + vignetteCenter[1] + vignetteCenter[2] >
        static_cast<int>(vignetteCorner[0]) * 3 + vignetteCorner[1] * 3 + vignetteCorner[2] * 3);

    clearSource({1.0f, 1.0f, 1.0f, 1.0f});
    settings = {};
    settings.Gamma = 1.0f;
    settings.ToneMapping = ToneMappingMode::ACES;
    REQUIRE(renderer.PostProcess(source, destination, settings, &postError));
    const auto aces = readDestination();
    REQUIRE(nearByte(aces[0], 205, 4));
    settings.ToneMapping = ToneMappingMode::Reinhard;
    REQUIRE(renderer.PostProcess(source, destination, settings, &postError));
    const auto reinhard = readDestination();
    REQUIRE(nearByte(reinhard[0], 128, 3));

    settings = {};
    settings.Exposure = -1.0f;
    postError.clear();
    REQUIRE_FALSE(renderer.PostProcess(source, destination, settings, &postError));
    REQUIRE_FALSE(postError.empty());
    settings = {};
    settings.ToneMapping = ToneMappingMode::None;
    settings.Gamma = 1.0f;
    postError.clear();
    REQUIRE_FALSE(renderer.PostProcess(source, source, settings, &postError));
    REQUIRE_FALSE(postError.empty());

    REQUIRE(renderer.BeginRenderTarget(source, {}));
    postError.clear();
    REQUIRE_FALSE(renderer.PostProcess(source, destination, settings, &postError));
    REQUIRE_FALSE(postError.empty());
    REQUIRE(renderer.EndRenderTarget());

    postError.clear();
    REQUIRE_FALSE(renderer.PostProcess(shadow, destination, settings, &postError));
    REQUIRE_FALSE(postError.empty());
    postError.clear();
    REQUIRE_FALSE(renderer.PostProcess(source, shadow, settings, &postError));
    REQUIRE_FALSE(postError.empty());
    REQUIRE(glGetError() == GL_NO_ERROR);

    renderer.DestroyRenderTarget(shadow);
    renderer.DestroyRenderTarget(destination);
    renderer.DestroyRenderTarget(source);
}

TEST_CASE("Renderer::DrawScene sorts opaque and transparent passes and reports statistics")
{
    using namespace Mofai;
    RequireDisplay();
    Window window;
    Renderer renderer;
    std::string error;
    REQUIRE(window.Create(WindowProperties{"Scene pass test", 64, 64, false, true}, &error));
    REQUIRE(renderer.Create(window, &error));

    RenderTargetHandle target, shadow;
    RenderTargetView targetView;
    REQUIRE(renderer.CreateRenderTarget(64, 64, target, &error));
    REQUIRE(renderer.CreateShadowMap(64, 64, shadow, &error));
    REQUIRE(renderer.GetRenderTargetView(target, targetView));

    const std::filesystem::path assets{MF_TEST_ASSET_DIR};
    constexpr RenderColor white{1.0f, 1.0f, 1.0f, 1.0f};
    constexpr std::array<RenderVertex, 4> quadVertices{{
        {{-0.5f, -0.5f, 0.0f}, white, {0.0f, 0.0f}},
        {{ 0.5f, -0.5f, 0.0f}, white, {1.0f, 0.0f}},
        {{ 0.5f,  0.5f, 0.0f}, white, {1.0f, 1.0f}},
        {{-0.5f,  0.5f, 0.0f}, white, {0.0f, 1.0f}}
    }};
    constexpr std::array<std::uint32_t, 6> quadIndices{0, 1, 2, 0, 2, 3};
    MeshHandle mesh;
    ShaderHandle shader;
    MaterialHandle greenMaterial, redMaterial, blueMaterial;
    REQUIRE(renderer.CreateMesh(quadVertices, quadIndices, mesh, &error));
    REQUIRE(renderer.CreateShaderFromFiles(
        assets / "shaders/mesh.vert", assets / "shaders/mesh.frag", shader, &error));
    REQUIRE(renderer.CreateMaterial(
        MaterialDescription{shader, RenderColor{0.0f, 1.0f, 0.0f, 1.0f}, {}},
        greenMaterial, &error));
    REQUIRE(renderer.CreateMaterial(
        MaterialDescription{shader, RenderColor{1.0f, 0.0f, 0.0f, 0.5f}, {}},
        redMaterial, &error));
    REQUIRE(renderer.CreateMaterial(
        MaterialDescription{shader, RenderColor{0.0f, 0.0f, 1.0f, 0.5f}, {}},
        blueMaterial, &error));

    Scene scene;
    auto addQuad = [&](MaterialHandle material, float z) {
        const Entity entity = scene.CreateEntity();
        scene.GetRegistry().Get<Transform>(entity).Position = {0.0f, 0.0f, z};
        auto& meshRenderer = scene.GetRegistry().Emplace<MeshRenderer>(entity);
        meshRenderer.Mesh = mesh;
        meshRenderer.Material = material;
        return entity;
    };
    // Insert front-to-back to ensure ordering is driven by depth rather than ECS order.
    const Entity frontRed = addQuad(redMaterial, -2.0f);
    (void)frontRed;
    const Entity backBlue = addQuad(blueMaterial, -3.0f);
    (void)backBlue;
    const Entity opaqueGreen = addQuad(greenMaterial, -4.0f);
    const Entity hidden = addQuad(greenMaterial, -1.0f);
    scene.GetRegistry().Get<MeshRenderer>(hidden).Visible = false;

    const Math::Matrix4 identity{1.0f};
    const auto projection = glm::ortho(-2.0f, 2.0f, -2.0f, 2.0f, 0.1f, 10.0f);
    REQUIRE(renderer.BeginRenderTarget(target, RenderColor{0.0f, 0.0f, 0.0f, 1.0f}));
    renderer.ResetRenderStatistics();
    REQUIRE(renderer.DrawScene(scene, identity, projection) == 3);
    const RenderStatistics sceneStats = renderer.GetRenderStatistics();
    REQUIRE(sceneStats.OpaqueDraws == 1);
    REQUIRE(sceneStats.TransparentDraws == 2);
    REQUIRE(sceneStats.SkippedDraws == 1);
    REQUIRE(renderer.EndRenderTarget());

    const auto blended = ReadColor(targetView, 32, 32);
    REQUIRE(blended[0] > blended[1] + 40);
    REQUIRE(blended[0] > blended[2] + 40);
    REQUIRE(std::abs(static_cast<int>(blended[1]) - static_cast<int>(blended[2])) <= 2);
    REQUIRE(blended[0] > 118);
    REQUIRE(blended[0] < 138);
    REQUIRE(blended[1] > 54);
    REQUIRE(blended[1] < 74);

    renderer.ResetRenderStatistics();
    REQUIRE(renderer.DrawDirectionalShadows(shadow, scene, identity, projection));
    REQUIRE(renderer.GetRenderStatistics().ShadowCasters == 1);
    scene.GetRegistry().Get<MeshRenderer>(opaqueGreen).CastShadows = false;
    renderer.ResetRenderStatistics();
    REQUIRE(renderer.DrawDirectionalShadows(shadow, scene, identity, projection));
    REQUIRE(renderer.GetRenderStatistics().ShadowCasters == 0);
    REQUIRE(glGetError() == GL_NO_ERROR);

    renderer.DestroyMaterial(blueMaterial);
    renderer.DestroyMaterial(redMaterial);
    renderer.DestroyMaterial(greenMaterial);
    REQUIRE(renderer.DestroyShader(shader, &error));
    renderer.DestroyMesh(mesh);
    renderer.DestroyRenderTarget(shadow);
    renderer.DestroyRenderTarget(target);
}

TEST_CASE("Default lit material samples directional shadows with configurable bias and strength")
{
    using namespace Mofai;
    RequireDisplay();
    Window window;
    Renderer renderer;
    std::string error;
    REQUIRE(window.Create(WindowProperties{"Default lit shadow test", 128, 128, false, true}, &error));
    REQUIRE(renderer.Create(window, &error));

    constexpr int width = 128;
    constexpr int height = 128;
    RenderTargetHandle target, shadow;
    RenderTargetView colorView;
    REQUIRE(renderer.CreateRenderTarget(width, height, target, &error));
    REQUIRE(renderer.CreateShadowMap(512, 512, shadow, &error));
    REQUIRE(renderer.GetRenderTargetView(target, colorView));

    constexpr RenderColor white{1.0f, 1.0f, 1.0f, 1.0f};
    constexpr std::array<RenderVertex, 4> planeVertices{{
        {{-1.0f, 0.0f, -1.0f}, white, {0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}},
        {{ 1.0f, 0.0f, -1.0f}, white, {1.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}},
        {{ 1.0f, 0.0f,  1.0f}, white, {1.0f, 1.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}},
        {{-1.0f, 0.0f,  1.0f}, white, {0.0f, 1.0f}, {0.0f, 1.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}}
    }};
    constexpr std::array<std::uint32_t, 6> planeIndices{0, 1, 2, 0, 2, 3};
    MeshHandle mesh;
    ShaderHandle shader;
    MaterialHandle material;
    REQUIRE(renderer.CreateMesh(planeVertices, planeIndices, mesh, &error));
    REQUIRE(renderer.CreateShader(
        Editor::GetDefaultLitVertexShaderSource(),
        Editor::GetDefaultLitFragmentShaderSource(), shader, &error));
    MaterialDescription description;
    description.Shader = shader;
    description.Tint = {0.9f, 0.7f, 0.5f, 1.0f};
    description.Roughness = 0.85f;
    REQUIRE(renderer.CreateMaterial(description, material, &error));

    Scene scene;
    const Entity receiver = scene.CreateEntity();
    auto& receiverRenderer = scene.GetRegistry().Emplace<MeshRenderer>(receiver);
    receiverRenderer.Mesh = mesh;
    receiverRenderer.Material = material;
    receiverRenderer.CastShadows = false;
    const Entity caster = scene.CreateEntity();
    scene.GetRegistry().Get<Transform>(caster).Position = {0.0f, 2.0f, 0.0f};
    auto& casterRenderer = scene.GetRegistry().Emplace<MeshRenderer>(caster);
    casterRenderer.Mesh = mesh;
    casterRenderer.Material = material;
    casterRenderer.CastShadows = true;

    const auto cameraView = glm::lookAt(
        Math::Vector3{4.0f, 3.0f, 4.0f}, Math::Vector3{0.0f, 0.0f, 0.0f}, Math::Vector3{0.0f, 1.0f, 0.0f});
    const auto projection = glm::perspective(glm::radians(45.0f), 1.0f, 0.1f, 100.0f);
    const auto lightView = glm::lookAt(
        Math::Vector3{0.0f, 20.0f, 0.0f}, Math::Vector3{0.0f, 0.0f, 0.0f}, Math::Vector3{0.0f, 0.0f, 1.0f});
    const auto lightProjection = glm::ortho(-10.0f, 10.0f, -10.0f, 10.0f, 0.1f, 40.0f);
    const Math::Vector4 clip = projection * cameraView * Math::Vector4{0.0f, 0.0f, 0.0f, 1.0f};
    const int pixelX = std::clamp(
        static_cast<int>((clip.x / clip.w * 0.5f + 0.5f) * width), 0, width - 1);
    const int pixelY = std::clamp(
        static_cast<int>((clip.y / clip.w * 0.5f + 0.5f) * height), 0, height - 1);

    SceneDrawSettings lighting;
    lighting.Enabled = true;
    lighting.AmbientColor = {0.05f, 0.05f, 0.05f};
    lighting.DirectionalDirection = {0.0f, -1.0f, 0.0f};
    lighting.DirectionalColor = {1.0f, 1.0f, 1.0f};
    lighting.ShadowMatrix = lightProjection * lightView;
    lighting.ShadowMap = shadow;
    lighting.ShadowBias = 0.002f;
    lighting.ShadowStrength = 1.0f;

    auto renderShadowed = [&]() {
        REQUIRE(renderer.DrawDirectionalShadows(shadow, scene, lightView, lightProjection));
        REQUIRE(renderer.BeginRenderTarget(target, RenderColor{0.0f, 0.0f, 0.0f, 1.0f}));
        REQUIRE(renderer.DrawScene(scene, cameraView, projection, lighting) == 2);
        REQUIRE(renderer.EndRenderTarget());
        return ReadColor(colorView, pixelX, pixelY);
    };

    casterRenderer.CastShadows = false;
    const auto unshadowed = renderShadowed();
    casterRenderer.CastShadows = true;
    const auto shadowed = renderShadowed();
    REQUIRE(static_cast<int>(unshadowed[0]) > static_cast<int>(shadowed[0]) + 80);
    REQUIRE(static_cast<int>(unshadowed[1]) > static_cast<int>(shadowed[1]) + 60);

    lighting.ShadowStrength = 0.5f;
    const auto partial = renderShadowed();
    REQUIRE(static_cast<int>(partial[0]) > static_cast<int>(shadowed[0]) + 20);
    REQUIRE(static_cast<int>(partial[0]) < static_cast<int>(unshadowed[0]) - 20);

    lighting.ShadowStrength = 0.0f;
    const auto disabled = renderShadowed();
    REQUIRE(std::abs(static_cast<int>(disabled[0]) - static_cast<int>(unshadowed[0])) <= 2);
    REQUIRE(std::abs(static_cast<int>(disabled[1]) - static_cast<int>(unshadowed[1])) <= 2);
    REQUIRE(glGetError() == GL_NO_ERROR);

    renderer.DestroyMaterial(material);
    REQUIRE(renderer.DestroyShader(shader, &error));
    renderer.DestroyMesh(mesh);
    renderer.DestroyRenderTarget(shadow);
    renderer.DestroyRenderTarget(target);
}

TEST_CASE("Viewport post-processing reuses and resizes its scene target")
{
    using namespace Mofai;
    namespace Ed = Mofai::Editor;
    RequireDisplay();
    Window window;
    Renderer renderer;
    std::string error;
    REQUIRE(window.Create(WindowProperties{"Viewport post-process test", 160, 128, false, true}, &error));
    REQUIRE(renderer.Create(window, &error));

    constexpr int width = 96;
    constexpr int height = 96;
    RenderTargetHandle target;
    RenderTargetView targetView;
    REQUIRE(renderer.CreateRenderTarget(width, height, target, &error));
    REQUIRE(renderer.GetRenderTargetView(target, targetView));

    Ed::ViewportEnvironmentSettings settings;
    settings.PostProcess.Enabled = true;
    settings.PostProcess.Exposure = 0.5f;
    settings.PostProcess.Gamma = 1.0f;
    settings.PostProcess.ToneMapping = ToneMappingMode::None;
    settings.PostProcess.Saturation = 1.0f;
    settings.PostProcess.VignetteStrength = 0.0f;
    REQUIRE(settings.IsValid());

    Ed::ViewportController controller;
    auto& camera = controller.GetCamera();
    camera.SetViewportSize(static_cast<float>(width), static_cast<float>(height));
    camera.Reset();
    camera.Focus({0.0f, 1.0f, 0.0f}, 2.0f);

    constexpr RenderColor white{1.0f, 1.0f, 1.0f, 1.0f};
    constexpr std::array<RenderVertex, 4> quadVertices{{
        {{-1.0f, -1.0f, 0.0f}, white, {0.0f, 0.0f}},
        {{ 1.0f, -1.0f, 0.0f}, white, {1.0f, 0.0f}},
        {{ 1.0f,  1.0f, 0.0f}, white, {1.0f, 1.0f}},
        {{-1.0f,  1.0f, 0.0f}, white, {0.0f, 1.0f}}
    }};
    constexpr std::array<std::uint32_t, 6> quadIndices{0, 1, 2, 0, 2, 3};
    MeshHandle mesh;
    ShaderHandle shader;
    MaterialHandle material;
    REQUIRE(renderer.CreateMesh(quadVertices, quadIndices, mesh, &error));
    const std::filesystem::path assets{MF_TEST_ASSET_DIR};
    REQUIRE(renderer.CreateShaderFromFiles(
        assets / "shaders/mesh.vert", assets / "shaders/mesh.frag", shader, &error));
    REQUIRE(renderer.CreateMaterial(
        MaterialDescription{shader, white, {}}, material, &error));
    Scene scene;
    const Entity entity = scene.CreateEntity();
    scene.GetRegistry().Get<Transform>(entity).Position = {0.0f, 1.0f, 0.0f};
    auto& meshRenderer = scene.GetRegistry().Emplace<MeshRenderer>(entity);
    meshRenderer.Mesh = mesh;
    meshRenderer.Material = material;

    Ed::ViewportRenderer viewport;
    REQUIRE(viewport.Initialize(renderer, settings, &error));

    auto readCenter = [&](const RenderTargetView& view) {
        Math::Vector2 screen;
        REQUIRE(camera.WorldToScreen({0.0f, 1.0f, 0.0f}, screen));
        const int x = std::clamp(static_cast<int>(screen.x), 0, view.Width - 1);
        const int y = std::clamp(static_cast<int>(screen.y), 0, view.Height - 1);
        return ReadColor(view, x, view.Height - 1 - y);
    };

    REQUIRE(viewport.Render(renderer, target, &scene, controller, &error));
    REQUIRE(glGetError() == GL_NO_ERROR);
    const auto first = readCenter(targetView);
    REQUIRE(first[0] >= 124);
    REQUIRE(first[0] <= 131);
    REQUIRE(first[1] >= 124);
    REQUIRE(first[1] <= 131);
    REQUIRE(first[2] >= 124);
    REQUIRE(first[2] <= 131);

    constexpr int resizedWidth = 128;
    constexpr int resizedHeight = 80;
    REQUIRE(renderer.ResizeRenderTarget(target, resizedWidth, resizedHeight, &error));
    RenderTargetView resizedView;
    REQUIRE(renderer.GetRenderTargetView(target, resizedView));
    camera.SetViewportSize(static_cast<float>(resizedWidth), static_cast<float>(resizedHeight));
    REQUIRE(viewport.Render(renderer, target, &scene, controller, &error));
    REQUIRE(glGetError() == GL_NO_ERROR);
    const auto resized = readCenter(resizedView);
    REQUIRE(resized[0] >= 124);
    REQUIRE(resized[0] <= 131);
    REQUIRE(resized[1] >= 124);
    REQUIRE(resized[1] <= 131);
    REQUIRE(resized[2] >= 124);
    REQUIRE(resized[2] <= 131);

    viewport.Shutdown(renderer);
    renderer.DestroyMaterial(material);
    REQUIRE(renderer.DestroyShader(shader, &error));
    renderer.DestroyMesh(mesh);
    renderer.DestroyRenderTarget(target);
}
