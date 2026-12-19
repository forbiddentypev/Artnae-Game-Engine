#include <Editor/TransformGizmo.h>
#include <Editor/ViewportController.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <limits>

namespace
{
    using namespace Artnae;
    namespace Ed = Artnae::Editor;

    Math::Vector2 Project(const Ed::EditorCamera& camera, const Math::Vector3& point)
    {
        Math::Vector2 screen;
        REQUIRE(camera.WorldToScreen(point, screen));
        return screen;
    }

    Ed::ViewportInput Input(const Math::Vector2& pointer)
    {
        Ed::ViewportInput input;
        input.Valid = input.Hovered = input.WindowFocused = true;
        input.ViewportWidth = 800;
        input.ViewportHeight = 600;
        input.PointerPosition = pointer;
        return input;
    }
}

TEST_CASE("Transform gizmo projects handles consistently and prioritizes the scale center")
{
    using namespace Artnae;
    namespace Ed = Artnae::Editor;
    Scene scene;
    const Entity entity = scene.CreateEntity();
    Ed::EditorCamera camera;
    camera.SetViewportSize(800, 600);
    camera.Orbit(0.7f, 0.4f);
    for (int projection = 0; projection < 2; ++projection)
    {
        for (const float distance : {0.0f, 3.0f})
        {
            camera.Zoom(distance);
            Ed::GizmoFrame frame;
            REQUIRE(Ed::TransformGizmo::MakeFrame(scene, entity, camera, Ed::GizmoSpace::World, frame));
            for (const auto handle : {Ed::GizmoHandle::X, Ed::GizmoHandle::Y, Ed::GizmoHandle::Z})
            {
                const auto axis = Ed::TransformGizmo::Axis(handle);
                const auto point = Project(camera, frame.Pivot + axis * frame.Size * 0.8f);
                REQUIRE(Ed::TransformGizmo::HitTest(frame, Ed::GizmoTool::Translate, camera, point) == handle);
            }
            const auto center = Project(camera, frame.Pivot);
            REQUIRE(Ed::TransformGizmo::HitTest(frame, Ed::GizmoTool::Scale, camera, center) == Ed::GizmoHandle::Center);
            REQUIRE(Ed::TransformGizmo::HitTest(frame, Ed::GizmoTool::Translate, camera, center + Math::Vector2{200}) ==
                Ed::GizmoHandle::None);
        }
        camera.ToggleProjectionMode();
        camera.SetViewportSize(800, 600);
    }
}

TEST_CASE("Transform gizmo translates rotates and scales from the original hierarchy snapshot")
{
    using namespace Artnae;
    namespace Ed = Artnae::Editor;
    Scene scene;
    const Entity parent = scene.CreateEntity();
    const Entity entity = scene.CreateEntity();
    REQUIRE(scene.SetParent(entity, parent));
    auto& registry = scene.GetRegistry();
    registry.Get<Transform>(parent) = {{1, 0, 0}, glm::angleAxis(0.5f, Math::Vector3{0,1,0}), {2,2,2}};
    registry.Get<Transform>(entity).Position = {-0.5f * std::cos(0.5f), 0, -0.5f * std::sin(0.5f)};
    Ed::EditorCamera camera;
    camera.SetViewportSize(800, 600);
    Ed::GizmoFrame frame;
    REQUIRE(Ed::TransformGizmo::MakeFrame(scene, entity, camera, Ed::GizmoSpace::World, frame));
    const auto start = Project(camera, frame.Pivot + Math::Vector3{1,0,0} * frame.Size * 0.6f);
    const auto end = Project(camera, frame.Pivot + Math::Vector3{1,0,0} * frame.Size * 0.9f);
    Ed::GizmoDrag drag;
    REQUIRE(Ed::TransformGizmo::BeginDrag(scene, entity, frame, Ed::GizmoTool::Translate,
        Ed::GizmoSpace::World, Ed::GizmoHandle::X, camera, start, drag));
    Transform result;
    REQUIRE(Ed::TransformGizmo::EvaluateDrag(drag, camera, end, result));
    registry.Get<Transform>(entity) = result;
    REQUIRE(glm::length(Math::Vector3{scene.GetWorldTransform(entity)[3]} -
        (frame.Pivot + Math::Vector3{0.3f * frame.Size,0,0})) < 0.001f);
    REQUIRE(Ed::TransformGizmo::EvaluateDrag(drag, camera, end, result));
    REQUIRE(Ed::TransformMath::Restore(scene, drag.Snapshot));

    const auto ringStart = Project(camera, frame.Pivot + Math::Vector3{1,0,0} * frame.Size);
    const auto ringEnd = Project(camera, frame.Pivot + Math::Vector3{0,1,0} * frame.Size);
    REQUIRE(Ed::TransformGizmo::HitTest(frame, Ed::GizmoTool::Rotate, camera, ringStart) != Ed::GizmoHandle::None);
    REQUIRE(Ed::TransformGizmo::BeginDrag(scene, entity, frame, Ed::GizmoTool::Rotate,
        Ed::GizmoSpace::World, Ed::GizmoHandle::Z, camera, ringStart, drag));
    REQUIRE(Ed::TransformGizmo::EvaluateDrag(drag, camera, ringEnd, result));
    REQUIRE(drag.TotalAngle == Catch::Approx(1.570796f).margin(0.03f));

    const auto center = Project(camera, frame.Pivot);
    REQUIRE(Ed::TransformGizmo::BeginDrag(scene, entity, frame, Ed::GizmoTool::Scale,
        Ed::GizmoSpace::Local, Ed::GizmoHandle::Center, camera, center, drag));
    REQUIRE(Ed::TransformGizmo::EvaluateDrag(drag, camera, center + Math::Vector2{40,-40}, result));
    REQUIRE(glm::length(result.Scale - Math::Vector3{2}) < 0.001f);
    REQUIRE(Ed::TransformGizmo::EvaluateDrag(drag, camera, center + Math::Vector2{-10000,10000}, result));
    REQUIRE(result.Scale.x == Catch::Approx(Ed::TransformGizmo::MinimumScaleFactor));
    REQUIRE(Ed::TransformGizmo::EvaluateDrag(drag, camera, center + Math::Vector2{100000,0}, result));
    REQUIRE(result.Scale.x == Catch::Approx(Ed::TransformGizmo::MaximumScaleFactor));
    const Entity root = scene.CreateEntity();
    REQUIRE(Ed::TransformGizmo::MakeFrame(scene, root, camera, Ed::GizmoSpace::World, frame));
    const auto scaleStart = Project(camera, frame.Pivot + Math::Vector3{1,0,0} * frame.Size * 0.6f);
    const auto scaleEnd = Project(camera, frame.Pivot + Math::Vector3{1,0,0} * frame.Size * 0.9f);
    REQUIRE(Ed::TransformGizmo::BeginDrag(scene, root, frame, Ed::GizmoTool::Scale,
        Ed::GizmoSpace::World, Ed::GizmoHandle::X, camera, scaleStart, drag));
    REQUIRE(Ed::TransformGizmo::EvaluateDrag(drag, camera, scaleEnd, result));
    REQUIRE(result.Scale.x > result.Scale.y);
    REQUIRE_FALSE(Ed::TransformGizmo::EvaluateDrag(drag, camera,
        {std::numeric_limits<float>::quiet_NaN(), 0}, result));
}

TEST_CASE("Viewport gizmo capture commits outside and restores on cancellation")
{
    using namespace Artnae;
    namespace Ed = Artnae::Editor;
    Scene scene;
    const Entity entity = scene.CreateEntity();
    Entity selection = entity;
    Ed::ViewportController controller;
    controller.GetCamera().SetViewportSize(800, 600);
    Ed::GizmoFrame frame;
    REQUIRE(Ed::TransformGizmo::MakeFrame(scene, entity, controller.GetCamera(), Ed::GizmoSpace::World, frame));
    const auto start = Project(controller.GetCamera(), frame.Pivot + Math::Vector3{1,0,0} * frame.Size * 0.7f);
    const auto end = Project(controller.GetCamera(), frame.Pivot + Math::Vector3{1,0,0} * frame.Size);
    auto hover = Input(start);
    controller.Update(hover, &scene, &selection);
    REQUIRE(controller.GetHoveredHandle() == Ed::GizmoHandle::X);
    REQUIRE(scene.GetRegistry().Get<Transform>(entity).Position == Math::Vector3{0});
    auto press = Input(start);
    press.Left = {true, true, false};
    controller.Update(press, &scene, &selection);
    REQUIRE(controller.GetInteractionState() == Ed::ViewportInteractionState::GizmoDragTranslate);
    REQUIRE(controller.GetActiveHandle() == Ed::GizmoHandle::X);
    auto move = Input(end);
    move.Left.Down = true;
    controller.Update(move, &scene, &selection);
    REQUIRE(scene.GetRegistry().Get<Transform>(entity).Position.x > 0);
    auto escape = Input(end);
    escape.Escape.Pressed = true;
    controller.Update(escape, &scene, &selection);
    REQUIRE(controller.WasEscapeConsumed());
    REQUIRE(scene.GetRegistry().Get<Transform>(entity).Position == Math::Vector3{0});
    controller.Update(press, &scene, &selection);
    controller.Update(move, &scene, &selection);
    auto release = Input(end);
    release.Hovered = false;
    release.Left.Released = true;
    controller.Update(release, &scene, &selection);
    REQUIRE_FALSE(controller.IsInteracting());
    REQUIRE(scene.GetRegistry().Get<Transform>(entity).Position.x > 0);
    REQUIRE(selection == entity);
}

TEST_CASE("Viewport gizmo cancels on focus loss and restricts tool shortcuts")
{
    using namespace Artnae;
    namespace Ed = Artnae::Editor;
    Scene scene;
    const Entity entity = scene.CreateEntity();
    Entity selection = entity;
    Ed::ViewportController controller;
    controller.GetCamera().SetViewportSize(800, 600);
    Ed::GizmoFrame frame;
    REQUIRE(Ed::TransformGizmo::MakeFrame(scene, entity, controller.GetCamera(), Ed::GizmoSpace::World, frame));
    const auto start = Project(controller.GetCamera(), frame.Pivot + Math::Vector3{1,0,0} * frame.Size * 0.7f);
    const auto end = start + Math::Vector2{25,0};
    auto input = Input(start);
    input.TextInputOwned = true;
    input.Left = {true,true,false};
    input.RotateToolPressed = true;
    controller.Update(input, &scene, &selection);
    REQUIRE_FALSE(controller.IsInteracting());
    REQUIRE(controller.GetGizmoTool() == Ed::GizmoTool::Translate);
    input = Input(start);
    input.RotateToolPressed = true;
    input.ToggleSpacePressed = true;
    controller.Update(input, &scene, &selection);
    REQUIRE(controller.GetGizmoTool() == Ed::GizmoTool::Rotate);
    REQUIRE(controller.GetGizmoSpace() == Ed::GizmoSpace::Local);
    controller.SetGizmoTool(Ed::GizmoTool::Translate);
    controller.SetGizmoSpace(Ed::GizmoSpace::World);
    input = Input(start);
    input.Left = {true,true,false};
    controller.Update(input, &scene, &selection);
    REQUIRE(controller.IsInteracting());
    input = Input(end);
    input.Left.Down = true;
    controller.Update(input, &scene, &selection);
    REQUIRE(scene.GetRegistry().Get<Transform>(entity).Position.x > 0);
    input.FocusLost = true;
    controller.Update(input, &scene, &selection);
    REQUIRE_FALSE(controller.IsInteracting());
    REQUIRE(scene.GetRegistry().Get<Transform>(entity).Position == Math::Vector3{0});
}
