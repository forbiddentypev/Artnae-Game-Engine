#include <Scene/Scene.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <vector>

TEST_CASE("Scene hierarchy tracks parent, children, and reparenting")
{
    Artnae::Scene scene;
    const auto root = scene.CreateEntity();
    const auto otherRoot = scene.CreateEntity();
    const auto child = scene.CreateEntity();
    const auto secondChild = scene.CreateEntity();

    REQUIRE(scene.SetParent(child, root));
    REQUIRE(scene.SetParent(secondChild, root));
    REQUIRE(scene.GetParent(child) == root);
    REQUIRE(scene.GetChildren(root) == std::vector<Artnae::Entity>{child, secondChild});

    REQUIRE(scene.SetParent(child, otherRoot));
    REQUIRE(scene.GetParent(child) == otherRoot);
    REQUIRE(scene.GetChildren(root) == std::vector<Artnae::Entity>{secondChild});
    REQUIRE(scene.GetChildren(otherRoot) == std::vector<Artnae::Entity>{child});
}

TEST_CASE("Scene hierarchy rejects self-parenting and cycles without changing links")
{
    Artnae::Scene scene;
    const auto root = scene.CreateEntity();
    const auto child = scene.CreateEntity();
    const auto grandchild = scene.CreateEntity();
    REQUIRE(scene.SetParent(child, root));
    REQUIRE(scene.SetParent(grandchild, child));

    REQUIRE_FALSE(scene.SetParent(root, root));
    REQUIRE_FALSE(scene.SetParent(root, grandchild));
    REQUIRE(scene.GetParent(child) == root);
    REQUIRE(scene.GetParent(grandchild) == child);
    REQUIRE_FALSE(scene.SetParent({}, root));
}

TEST_CASE("Scene world transforms compose from root to local transforms")
{
    Artnae::Scene scene;
    const auto root = scene.CreateEntity();
    const auto child = scene.CreateEntity();
    const auto grandchild = scene.CreateEntity();
    scene.GetRegistry().Get<Artnae::Transform>(root).Position = {3.0f, 0.0f, 0.0f};
    scene.GetRegistry().Get<Artnae::Transform>(child).Position = {0.0f, 4.0f, 0.0f};
    scene.GetRegistry().Get<Artnae::Transform>(grandchild).Position = {0.0f, 0.0f, 5.0f};
    REQUIRE(scene.SetParent(child, root));
    REQUIRE(scene.SetParent(grandchild, child));

    const auto worldOrigin = scene.GetWorldTransform(grandchild) * Artnae::Math::Vector4{0.0f, 0.0f, 0.0f, 1.0f};
    REQUIRE(worldOrigin.x == Catch::Approx(3.0f));
    REQUIRE(worldOrigin.y == Catch::Approx(4.0f));
    REQUIRE(worldOrigin.z == Catch::Approx(5.0f));
}

TEST_CASE("Detaching preserves local transform and makes the entity a root")
{
    Artnae::Scene scene;
    const auto root = scene.CreateEntity();
    const auto child = scene.CreateEntity();
    scene.GetRegistry().Get<Artnae::Transform>(root).Position.x = 10.0f;
    scene.GetRegistry().Get<Artnae::Transform>(child).Position.x = 2.0f;
    REQUIRE(scene.SetParent(child, root));

    REQUIRE(scene.Detach(child));
    REQUIRE_FALSE(scene.Detach(child));
    REQUIRE_FALSE(scene.GetParent(child));
    const auto worldOrigin = scene.GetWorldTransform(child) * Artnae::Math::Vector4{0.0f, 0.0f, 0.0f, 1.0f};
    REQUIRE(worldOrigin.x == Catch::Approx(2.0f));
}

TEST_CASE("Destroying an entity promotes its direct children and preserves their local transforms")
{
    Artnae::Scene scene;
    const auto parent = scene.CreateEntity();
    const auto child = scene.CreateEntity();
    const auto grandchild = scene.CreateEntity();
    scene.GetRegistry().Get<Artnae::Transform>(parent).Position.x = 10.0f;
    scene.GetRegistry().Get<Artnae::Transform>(child).Position.x = 2.0f;
    REQUIRE(scene.SetParent(child, parent));
    REQUIRE(scene.SetParent(grandchild, child));

    REQUIRE(scene.DestroyEntity(parent));
    REQUIRE_FALSE(scene.DestroyEntity(parent));
    REQUIRE_FALSE(scene.GetParent(child));
    REQUIRE(scene.GetParent(grandchild) == child);
    REQUIRE(scene.GetRegistry().IsAlive(child));
    REQUIRE(scene.GetRegistry().IsAlive(grandchild));
    const auto worldOrigin = scene.GetWorldTransform(child) * Artnae::Math::Vector4{0.0f, 0.0f, 0.0f, 1.0f};
    REQUIRE(worldOrigin.x == Catch::Approx(2.0f));
}
