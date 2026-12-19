#include <Editor/TransformGizmo.h>
#include <Editor/ViewportController.h>
#include <Editor/ViewportRenderer.h>

#include <catch2/catch_test_macros.hpp>
#include <glad/gl.h>

#include <array>
#include <cmath>
#include <cstdlib>
#include <string>

namespace
{
    std::array<unsigned char, 4> ReadPixel(const Artnae::RenderTargetView& view, const Artnae::Math::Vector2& point)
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
            glReadPixels(static_cast<int>(point.x), view.Height - 1 - static_cast<int>(point.y),
                1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel.data());
        glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(previous));
        glDeleteFramebuffers(1, &framebuffer);
        return pixel;
    }
}

TEST_CASE("Gizmo handles respect depth and highlight on top of occluders")
{
    using namespace Artnae;
    namespace Ed = Artnae::Editor;
    if (!std::getenv("ARTNAE_REQUIRE_GRAPHICS_TEST") && !std::getenv("DISPLAY") &&
        !std::getenv("WAYLAND_DISPLAY"))
        SKIP("No display available for gizmo graphics test.");

    Window window;
    Renderer renderer;
    std::string error;
    REQUIRE(window.Create(WindowProperties{"Gizmo test", 320, 240, false, true}, &error));
    REQUIRE(renderer.Create(window, &error));
    RenderTargetHandle target;
    RenderTargetView view;
    REQUIRE(renderer.CreateRenderTarget(320, 240, target, &error));
    REQUIRE(renderer.GetRenderTargetView(target, view));
    constexpr const char* vertex = R"glsl(
#version 330 core
layout(location=0) in vec3 p;
uniform mat4 u_Model, u_View, u_Projection;
void main() { gl_Position = u_Projection * u_View * u_Model * vec4(p, 1); }
)glsl";
    constexpr const char* fragment = R"glsl(
#version 330 core
uniform vec4 u_Tint;
out vec4 color;
void main() { color = u_Tint; }
)glsl";
    ShaderHandle shader;
    MaterialHandle material;
    REQUIRE(renderer.CreateShader(vertex, fragment, shader, &error));
    REQUIRE(renderer.CreateMaterial({shader, {0, 1, 0, 1}, {}}, material, &error));
    constexpr RenderColor white{1,1,1,1};
    const std::array<RenderVertex, 4> vertices{{
        {{-5,-5,1},white,{}}, {{5,-5,1},white,{}}, {{5,5,1},white,{}}, {{-5,5,1},white,{}}
    }};
    constexpr std::array<std::uint32_t, 6> indices{0,1,2,0,2,3};
    MeshHandle mesh;
    REQUIRE(renderer.CreateMesh(vertices, indices, mesh, &error));
    Scene scene;
    const auto selected = scene.CreateEntity();
    const auto occluder = scene.CreateEntity();
    auto& component = scene.GetRegistry().Emplace<MeshRenderer>(occluder);
    component.Mesh = mesh;
    component.Material = material;
    Ed::ViewportController controller;
    controller.GetCamera().SetViewportSize(320, 240);
    Ed::GizmoFrame frame;
    REQUIRE(Ed::TransformGizmo::MakeFrame(scene, selected, controller.GetCamera(), Ed::GizmoSpace::World, frame));
    Ed::ViewportRenderer viewport;
    REQUIRE(viewport.Initialize(renderer, &error));
    Math::Vector2 point;
    REQUIRE(controller.GetCamera().WorldToScreen(frame.Pivot + Math::Vector3{1,0,0} * frame.Size * 0.85f, point));
    auto render = [&]() {
        REQUIRE(viewport.Render(renderer, target, &scene, controller, &error, selected));
        REQUIRE(glGetError() == GL_NO_ERROR);
        REQUIRE(glIsEnabled(GL_DEPTH_TEST) == GL_TRUE);
        REQUIRE(glIsEnabled(GL_BLEND) == GL_FALSE);
        return ReadPixel(view, point);
    };
    auto normal = render();
    REQUIRE(normal[1] > 200);
    REQUIRE(normal[0] < 50);
    Ed::ViewportInput input;
    input.Valid = input.Hovered = input.WindowFocused = true;
    input.ViewportWidth = 320;
    input.ViewportHeight = 240;
    input.PointerPosition = point;
    Entity selection = selected;
    controller.Update(input, &scene, &selection);
    REQUIRE(controller.GetHoveredHandle() == Ed::GizmoHandle::X);
    auto hover = render();
    REQUIRE(hover[0] > 200);
    REQUIRE(hover[1] < 180);
    input.Left = {true, true, false};
    controller.Update(input, &scene, &selection);
    REQUIRE(controller.GetActiveHandle() == Ed::GizmoHandle::X);
    auto active = render();
    REQUIRE(active[0] > 200);
    REQUIRE(active[1] > hover[1]);
    input.Left = {true, false, false};
    input.PointerPosition.x += 15.0f;
    controller.Update(input, &scene, &selection);
    REQUIRE(scene.GetRegistry().Get<Transform>(selected).Position.x > 0.0f);
    REQUIRE(Ed::TransformGizmo::MakeFrame(scene, selected, controller.GetCamera(), Ed::GizmoSpace::World, frame));
    REQUIRE(controller.GetCamera().WorldToScreen(frame.Pivot + Math::Vector3{1,0,0} * frame.Size * 0.85f, point));
    auto movedActive = render();
    REQUIRE(movedActive[0] > 200);
    REQUIRE(movedActive[1] > hover[1]);
    controller.CancelInteraction();
    viewport.Shutdown(renderer);
    renderer.DestroyMaterial(material);
    REQUIRE(renderer.DestroyShader(shader, &error));
    renderer.DestroyMesh(mesh);
    renderer.DestroyRenderTarget(target);
    REQUIRE(glGetError() == GL_NO_ERROR);
}
