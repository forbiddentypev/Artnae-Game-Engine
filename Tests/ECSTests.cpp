#include <ECS/ECS.h>

#include <catch2/catch_test_macros.hpp>

#include <vector>

namespace
{
    struct Position { int Value = 0; };
    struct Velocity { int Value = 0; };
}

TEST_CASE("Registry reuses destroyed entity indices with a new generation")
{
    Artnae::Registry registry;
    const auto first = registry.Create();
    REQUIRE(registry.IsAlive(first));
    REQUIRE(registry.Destroy(first));
    REQUIRE_FALSE(registry.IsAlive(first));

    const auto replacement = registry.Create();
    REQUIRE(replacement.GetIndex() == first.GetIndex());
    REQUIRE(replacement.GetGeneration() != first.GetGeneration());
    REQUIRE_FALSE(registry.Destroy(first));
}

TEST_CASE("Registry iterates matching components and updates values")
{
    Artnae::Registry registry;
    const auto matching = registry.Create();
    const auto partial = registry.Create();
    registry.Emplace<Position>(matching, 2);
    registry.Emplace<Velocity>(matching, 3);
    registry.Emplace<Position>(partial, 7);

    int visits = 0;
    registry.Each<Position, Velocity>([&visits](Artnae::Entity, Position& position, Velocity& velocity) {
        position.Value += velocity.Value;
        ++visits;
    });
    REQUIRE(visits == 1);
    REQUIRE(registry.Get<Position>(matching).Value == 5);
    REQUIRE(registry.Get<Position>(partial).Value == 7);

    const auto& readOnlyRegistry = registry;
    std::vector<int> values;
    readOnlyRegistry.Each<Position>([&values](Artnae::Entity, const Position& position) {
        values.push_back(position.Value);
    });
    REQUIRE(values.size() == 2);
}

TEST_CASE("Destroying an entity removes its components")
{
    Artnae::Registry registry;
    const auto entity = registry.Create();
    registry.Emplace<Position>(entity, 12);
    REQUIRE(registry.Destroy(entity));
    REQUIRE_FALSE(registry.Has<Position>(entity));
}
