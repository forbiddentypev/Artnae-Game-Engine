#include <Editor/Editor.h>
#include <Editor/ViewportPicking.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <limits>

namespace
{
    using namespace Artnae;
    namespace Ed = Artnae::Editor;

    Ed::ViewportInput ClickInput()
    {
        Ed::ViewportInput input;
        input.Valid = input.Hovered = input.WindowFocused = true;
        input.ViewportWidth = 800;
        input.ViewportHeight = 600;
        input.PointerPosition = {400, 300};
        return input;
    }
}

TEST_CASE("Viewport picking intersects transformed bounds in world distance order")
{
    using namespace Artnae;
    namespace Ed = Artnae::Editor;
    Scene scene;
    const Entity parent = scene.CreateEntity();
    const Entity child = scene.CreateEntity();
    const Entity farther = scene.CreateEntity();
    REQUIRE(scene.SetParent(child, parent));
    auto& registry = scene.GetRegistry();
    registry.Get<Transform>(parent) = {{1, 2, 0}, glm::angleAxis(0.7f, Math::Vector3{0, 1, 0}), {2, 3, 4}};
    registry.Get<Transform>(child).Position = {0, 0, 1};
    const auto world = scene.GetWorldTransform(child);
    const Math::Vector3 center{world[3]};
    const Math::Vector3 direction = glm::normalize(Math::Vector3{world[2]});
    const MeshBounds bounds{{-1, -1, -1}, {1, 1, 1}};
    Math::Matrix4 distant{1.0f};
    distant[3] = Math::Vector4{center - direction * 15.0f, 1};
    std::array candidates{
        Ed::ViewportPickCandidate{farther, distant, bounds},
        Ed::ViewportPickCandidate{child, world, bounds}
    };
    const Ed::CameraRay ray{center + direction * 10.0f, -direction * 2.0f};
    const auto hit = Ed::PickViewport(ray, candidates);
    REQUIRE(hit.EntityId == child);
    REQUIRE(hit.Distance == Catch::Approx(6.0f).margin(0.001f));
    REQUIRE_FALSE(Ed::PickViewport({ray.Origin, -ray.Direction}, candidates).EntityId);
    candidates[1].Visible = false;
    REQUIRE(Ed::PickViewport(ray, candidates).EntityId == farther);
    candidates[1].Visible = true;
    candidates[1].WorldTransform[0] = Math::Vector4{0};
    REQUIRE(Ed::PickViewport(ray, candidates).EntityId == farther);
    candidates[1].WorldTransform[0][0] = std::numeric_limits<float>::quiet_NaN();
    REQUIRE(Ed::PickViewport(ray, candidates).EntityId == farther);
    REQUIRE_FALSE(Ed::PickViewport({{0, 0, 0}, {0, 0, 0}}, candidates).EntityId);
}

TEST_CASE("Viewport click ownership cancels drags and navigation and scene changes")
{
    using namespace Artnae;
    namespace Ed = Artnae::Editor;
    Scene scene;
    Scene other;
    const Entity entity = scene.CreateEntity();
    Entity selection = entity;
    Ed::ViewportController controller;
    auto press = ClickInput();
    press.Left = {true, true, false};
    controller.Update(press, &scene, &selection);
    REQUIRE(controller.IsPicking());
    auto move = ClickInput();
    move.Left.Down = true;
    move.PointerPosition.x += 4.0f;
    controller.Update(move, &scene, &selection);
    REQUIRE_FALSE(controller.IsPicking());
    auto release = ClickInput();
    release.Left.Released = true;
    controller.Update(release, &scene, &selection);
    REQUIRE(selection == entity);

    controller.Update(press, &scene, &selection);
    REQUIRE(controller.IsPicking());
    move = ClickInput();
    move.Hovered = false;
    move.Left.Down = true;
    controller.Update(move, &scene, &selection);
    REQUIRE_FALSE(controller.IsPicking());
    controller.Update(press, &scene, &selection);
    REQUIRE(controller.IsPicking());
    controller.Update(release, &other, &selection);
    REQUIRE_FALSE(controller.IsPicking());
    REQUIRE(selection == entity);

    controller.Update(press, &scene, &selection);
    auto fly = ClickInput();
    fly.Right = {true, true, false};
    controller.Update(fly, &scene, &selection);
    REQUIRE_FALSE(controller.IsPicking());
    REQUIRE(controller.GetInteractionState() == Ed::ViewportInteractionState::CameraFly);
    REQUIRE(selection == entity);
    controller.CancelInteraction();

    Ed::Editor editor;
    editor.SetActiveScene(&scene);
    REQUIRE(editor.SetSelection(entity));
    REQUIRE(editor.GetSelection() == entity);
    editor.SetActiveScene(&other);
    REQUIRE_FALSE(editor.GetSelection());
    REQUIRE_FALSE(editor.SetSelection(entity));
}

TEST_CASE("Viewport center ray remains accurate after aspect changes")
{
    using namespace Artnae;
    namespace Ed = Artnae::Editor;
    Scene scene;
    const Entity entity = scene.CreateEntity();
    const std::array candidates{Ed::ViewportPickCandidate{entity, Math::Matrix4{1},
        MeshBounds{{-1, -1, -1}, {1, 1, 1}}}};
    Ed::EditorCamera camera;
    for (const Math::Vector2 size : {Math::Vector2{1200, 400}, Math::Vector2{400, 1200}})
    {
        camera.SetViewportSize(size.x, size.y);
        REQUIRE(Ed::PickViewport(camera.ScreenPointToRay(size.x / 2, size.y / 2), candidates).EntityId == entity);
        camera.ToggleProjectionMode();
        REQUIRE(Ed::PickViewport(camera.ScreenPointToRay(size.x / 2, size.y / 2), candidates).EntityId == entity);
        camera.ToggleProjectionMode();
    }
}
