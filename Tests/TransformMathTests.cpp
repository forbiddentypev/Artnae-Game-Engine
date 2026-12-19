#include <Editor/TransformMath.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <limits>

namespace
{
    using namespace Artnae;
    namespace TM = Artnae::Editor::TransformMath;
    constexpr float Tolerance = 0.0002f;

    bool Near(const Math::Vector3& a, const Math::Vector3& b)
    {
        return glm::length(a - b) < Tolerance;
    }

    bool Near(const Math::Matrix4& a, const Math::Matrix4& b)
    {
        for (int column = 0; column < 4; ++column)
            for (int row = 0; row < 4; ++row)
                if (std::abs(a[column][row] - b[column][row]) >= Tolerance)
                    return false;
        return true;
    }

    bool SameRotation(const Math::Quaternion& a, const Math::Quaternion& b)
    {
        return std::abs(glm::dot(a, b)) > 1.0f - Tolerance;
    }
}

TEST_CASE("TransformMath composes and decomposes hierarchical TRS")
{
    using namespace Artnae;
    namespace TM = Artnae::Editor::TransformMath;
    Scene scene;
    const Entity root = scene.CreateEntity();
    const Entity child = scene.CreateEntity();
    const Entity leaf = scene.CreateEntity();
    REQUIRE(scene.SetParent(child, root));
    REQUIRE(scene.SetParent(leaf, child));
    auto& registry = scene.GetRegistry();
    registry.Get<Transform>(root) = {{1, 2, 3}, glm::angleAxis(0.7f, Math::Vector3{0, 1, 0}), {2, 2, 2}};
    registry.Get<Transform>(child) = {{2, 0, -1}, glm::angleAxis(0.4f, Math::Vector3{1, 0, 0}), {1, 3, 2}};
    registry.Get<Transform>(leaf).Position = {0, 1, 0};
    for (const Entity entity : {root, child, leaf})
    {
        Math::Matrix4 world;
        REQUIRE(TM::GetWorldMatrix(scene, entity, world));
        REQUIRE(Near(world, scene.GetWorldTransform(entity)));
    }
    const auto original = registry.Get<Transform>(child);
    Transform decomposed;
    REQUIRE(TM::Decompose(original.GetMatrix(), decomposed));
    REQUIRE(Near(decomposed.GetMatrix(), original.GetMatrix()));
    REQUIRE(TM::WorldToLocal(scene.GetWorldTransform(root), scene.GetWorldTransform(child), decomposed));
    REQUIRE(Near(decomposed.GetMatrix(), original.GetMatrix()));
}

TEST_CASE("TransformMath world position is exact with rotated nonuniform parents")
{
    using namespace Artnae;
    namespace TM = Artnae::Editor::TransformMath;
    Scene scene;
    const Entity root = scene.CreateEntity();
    const Entity child = scene.CreateEntity();
    auto& registry = scene.GetRegistry();
    registry.Get<Transform>(root) = {{3, 1, -2}, glm::angleAxis(0.8f, Math::Vector3{0, 1, 0}), {2, 3, 4}};
    registry.Get<Transform>(child) = {{1, 2, 3}, glm::angleAxis(0.3f, Math::Vector3{1, 0, 0}), {1, 2, 1}};
    REQUIRE(scene.SetParent(child, root));
    for (const Entity entity : {root, child})
    {
        TM::Snapshot snapshot;
        REQUIRE(TM::Capture(scene, entity, snapshot));
        Transform result;
        const Math::Vector3 target{7, -3, 5};
        REQUIRE(TM::SetWorldPosition(snapshot, target, result));
        REQUIRE(SameRotation(result.Rotation, snapshot.InitialLocal.Rotation));
        REQUIRE(Near(result.Scale, snapshot.InitialLocal.Scale));
        registry.Get<Transform>(entity) = result;
        REQUIRE(Near(Math::Vector3{scene.GetWorldTransform(entity)[3]}, target));
        REQUIRE(TM::Restore(scene, snapshot));
        REQUIRE(Near(registry.Get<Transform>(entity).GetMatrix(), snapshot.InitialLocal.GetMatrix()));
    }
}

TEST_CASE("TransformMath world rotation and scale use the captured pose")
{
    using namespace Artnae;
    namespace TM = Artnae::Editor::TransformMath;
    Scene scene;
    const Entity parent = scene.CreateEntity();
    const Entity child = scene.CreateEntity();
    REQUIRE(scene.SetParent(child, parent));
    auto& registry = scene.GetRegistry();
    registry.Get<Transform>(parent) = {{2, 1, 0}, glm::angleAxis(0.7f, Math::Vector3{0, 1, 0}), {2, 2, 2}};
    registry.Get<Transform>(child) = {{1, 0, 0}, glm::angleAxis(0.3f, Math::Vector3{0, 0, 1}), {1, 2, 3}};
    TM::Snapshot snapshot;
    REQUIRE(TM::Capture(scene, child, snapshot));
    const Math::Vector3 pivot{snapshot.InitialWorld[3]};
    for (const Math::Vector3 axis : {Math::Vector3{1, 0, 0}, Math::Vector3{0, 1, 0}, Math::Vector3{0, 0, 1}})
    {
        const auto delta = glm::angleAxis(0.5f, axis);
        Transform result;
        REQUIRE(TM::RotateWorld(snapshot, delta, pivot, result));
        registry.Get<Transform>(child) = result;
        Transform world;
        REQUIRE(TM::Decompose(scene.GetWorldTransform(child), world));
        Transform initialWorld;
        REQUIRE(TM::Decompose(snapshot.InitialWorld, initialWorld));
        REQUIRE(SameRotation(world.Rotation, delta * initialWorld.Rotation));
        REQUIRE(Near(world.Position, pivot));
    }
    Transform scaled;
    REQUIRE(TM::ScaleWorld(snapshot, {2, 2, 2}, pivot, scaled));
    REQUIRE(Near(scaled.Scale, snapshot.InitialLocal.Scale * 2.0f));
    // World axis scaling of a rotated object requires shear, which TRS cannot store.
    REQUIRE_FALSE(TM::ScaleWorld(snapshot, {2, 1, 1}, pivot, scaled));
    REQUIRE(TM::Restore(scene, snapshot));
    REQUIRE(TM::ScaleWorld(snapshot, {2, 2, 2}, pivot, scaled));
    registry.Get<Transform>(child) = scaled;
    REQUIRE(Near(Math::Vector3{scene.GetWorldTransform(child)[3]}, pivot));

    Transform rotated;
    const auto delta = glm::angleAxis(0.5f, Math::Vector3{0, 1, 0});
    const Math::Vector3 offsetPivot{0, 0, 0};
    REQUIRE(TM::RotateWorld(snapshot, delta, offsetPivot, rotated));
    registry.Get<Transform>(child) = rotated;
    REQUIRE(Near(Math::Vector3{scene.GetWorldTransform(child)[3]}, delta * pivot));

    registry.Get<Transform>(parent).Scale = {2, 3, 4};
    REQUIRE(TM::Capture(scene, child, snapshot));
    REQUIRE_FALSE(TM::RotateWorld(snapshot, delta, offsetPivot, rotated));
}

TEST_CASE("TransformMath local operations validate results and restore exact snapshots")
{
    using namespace Artnae;
    namespace TM = Artnae::Editor::TransformMath;
    Scene scene;
    const Entity parent = scene.CreateEntity();
    const Entity child = scene.CreateEntity();
    REQUIRE(scene.SetParent(child, parent));
    auto& registry = scene.GetRegistry();
    registry.Get<Transform>(parent).Scale = {2, 3, 4};
    auto& local = registry.Get<Transform>(child);
    local = {{1, 2, 3}, glm::angleAxis(1.0f, Math::Vector3{0, 0, 1}), {2, 3, 4}};
    TM::Snapshot snapshot;
    REQUIRE(TM::Capture(scene, child, snapshot));
    Transform result;
    REQUIRE(TM::TranslateLocal(local, {1, 0, 0}, result));
    REQUIRE(Near(result.Position, local.Position + local.Rotation * Math::Vector3{1, 0, 0}));
    REQUIRE(TM::RotateLocal(local, glm::angleAxis(0.4f, Math::Vector3{1, 0, 0}), result));
    REQUIRE(SameRotation(result.Rotation, local.Rotation * glm::angleAxis(0.4f, Math::Vector3{1, 0, 0})));
    REQUIRE(TM::ScaleLocal(local, {2, 0.5f, 3}, result));
    REQUIRE(Near(result.Scale, Math::Vector3{4, 1.5f, 12}));
    local = result;
    REQUIRE(Near(Math::Vector3{scene.GetWorldTransform(child)[3]}, {2, 6, 12}));
    REQUIRE(TM::Restore(scene, snapshot));
    REQUIRE(local.Position == snapshot.InitialLocal.Position);
    REQUIRE(local.Rotation == snapshot.InitialLocal.Rotation);
    REQUIRE(local.Scale == snapshot.InitialLocal.Scale);
    const Transform sentinel = result;
    REQUIRE_FALSE(TM::ScaleLocal(local, {0, 1, 1}, result));
    REQUIRE_FALSE(TM::TranslateLocal(local, {std::numeric_limits<float>::infinity(), 0, 0}, result));
    REQUIRE_FALSE(TM::RotateLocal(local, {0, 0, 0, 0}, result));
    REQUIRE(Near(result.GetMatrix(), sentinel.GetMatrix()));
    REQUIRE(scene.Detach(child));
    REQUIRE_FALSE(TM::Restore(scene, snapshot));
}
