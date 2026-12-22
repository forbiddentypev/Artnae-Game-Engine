#include <Scene/Scene.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace
{
    std::filesystem::path SceneTestFile(const char* suffix)
    {
        return std::filesystem::temp_directory_path() / (std::string("mofai_scene_") + suffix + ".scene");
    }
}

TEST_CASE("Scene round trips local transforms and hierarchy through a versioned file")
{
    const auto file = SceneTestFile("roundtrip");
    Mofai::Scene source;
    const auto root = source.CreateEntity();
    const auto child = source.CreateEntity();
    const auto secondRoot = source.CreateEntity();
    auto& rootTransform = source.GetRegistry().Get<Mofai::Transform>(root);
    rootTransform.Position = {3.5f, -2.0f, 7.0f};
    rootTransform.Scale = {2.0f, 1.5f, 0.5f};
    auto& childTransform = source.GetRegistry().Get<Mofai::Transform>(child);
    childTransform.Position = {-1.0f, 4.0f, 2.5f};
    childTransform.Rotation = {0.9238795f, 0.0f, 0.3826834f, 0.0f};
    source.GetRegistry().Get<Mofai::Transform>(secondRoot).Position.x = 12.0f;
    REQUIRE(source.SetParent(child, root));

    std::string error;
    REQUIRE(source.SaveToFile(file, &error));
    REQUIRE(error.empty());

    Mofai::Scene restored;
    const auto oldEntity = restored.CreateEntity();
    REQUIRE(restored.LoadFromFile(file, &error));
    REQUIRE(error.empty());
    REQUIRE_FALSE(restored.GetRegistry().IsAlive(oldEntity));

    const auto entities = restored.GetEntities();
    REQUIRE(entities.size() == 3);
    REQUIRE(restored.GetParent(entities[1]) == entities[0]);
    REQUIRE(restored.GetChildren(entities[0]) == std::vector<Mofai::Entity>{entities[1]});

    const auto& restoredRoot = restored.GetRegistry().Get<Mofai::Transform>(entities[0]);
    REQUIRE(restoredRoot.Position.x == Catch::Approx(rootTransform.Position.x));
    REQUIRE(restoredRoot.Position.y == Catch::Approx(rootTransform.Position.y));
    REQUIRE(restoredRoot.Scale.z == Catch::Approx(rootTransform.Scale.z));
    const auto& restoredChild = restored.GetRegistry().Get<Mofai::Transform>(entities[1]);
    REQUIRE(restoredChild.Position.z == Catch::Approx(childTransform.Position.z));
    REQUIRE(restoredChild.Rotation.y == Catch::Approx(childTransform.Rotation.y));

    const auto originalWorld = source.GetWorldTransform(child);
    const auto restoredWorld = restored.GetWorldTransform(entities[1]);
    for (int column = 0; column < 4; ++column)
    {
        for (int row = 0; row < 4; ++row)
            REQUIRE(restoredWorld[column][row] == Catch::Approx(originalWorld[column][row]));
    }

    restored.Clear();
    REQUIRE(restored.GetEntities().empty());
    std::error_code ignored;
    std::filesystem::remove(file, ignored);
}

TEST_CASE("Scene file replacement keeps a recovery copy and removes temporary output")
{
    const auto file = SceneTestFile("atomic_save");
    const auto backup = std::filesystem::path{file.string() + ".bak"};
    const auto temporary = std::filesystem::path{file.string() + ".tmp"};
    std::error_code ignored;
    std::filesystem::remove(file, ignored);
    std::filesystem::remove(backup, ignored);
    std::filesystem::remove(temporary, ignored);

    Mofai::Scene scene;
    const Mofai::Entity entity = scene.CreateEntity("Before Save");
    std::string error;
    REQUIRE(scene.SaveToFile(file, &error));
    REQUIRE(error.empty());
    std::ifstream firstInput(file, std::ios::binary);
    const std::string firstContents{std::istreambuf_iterator<char>{firstInput},
        std::istreambuf_iterator<char>{}};
    REQUIRE_FALSE(firstContents.empty());

    scene.SetName(entity, "After Save");
    REQUIRE(scene.SaveToFile(file, &error));
    REQUIRE(error.empty());
    REQUIRE(std::filesystem::is_regular_file(backup));
    std::ifstream backupInput(backup, std::ios::binary);
    const std::string backupContents{std::istreambuf_iterator<char>{backupInput},
        std::istreambuf_iterator<char>{}};
    REQUIRE(backupContents == firstContents);
    REQUIRE_FALSE(std::filesystem::exists(temporary));

    Mofai::Scene restored;
    REQUIRE(restored.LoadFromFile(file, &error));
    REQUIRE(restored.GetName(restored.GetEntities().front()) == "After Save");

    std::filesystem::remove(file, ignored);
    std::filesystem::remove(backup, ignored);
    std::filesystem::remove(temporary, ignored);
}

TEST_CASE("Invalid scene files are rejected without replacing the current scene")
{
    const auto file = SceneTestFile("invalid_cycle");
    {
        std::ofstream output(file);
        output << "MF_SCENE 1\n"
            << "entities 2\n"
            << "entity 0 1 0 0 0 0 0 0 1 1 1 1\n"
            << "entity 1 0 0 0 0 0 0 0 1 1 1 1\n";
    }

    Mofai::Scene scene;
    const auto existing = scene.CreateEntity();
    scene.GetRegistry().Get<Mofai::Transform>(existing).Position.x = 42.0f;
    std::string error;
    REQUIRE_FALSE(scene.LoadFromFile(file, &error));
    REQUIRE_FALSE(error.empty());
    REQUIRE(scene.GetEntities() == std::vector<Mofai::Entity>{existing});
    REQUIRE(scene.GetRegistry().Get<Mofai::Transform>(existing).Position.x == Catch::Approx(42.0f));

    std::error_code ignored;
    std::filesystem::remove(file, ignored);
}

TEST_CASE("Scene files with the legacy Artnae signature remain loadable and save using Mofai identity")
{
    const auto file = SceneTestFile("legacy_signature");
    const auto savedFile = SceneTestFile("legacy_signature_saved");
    std::error_code ignored;
    std::filesystem::remove(file, ignored);
    std::filesystem::remove(savedFile, ignored);
    {
        std::ofstream output(file, std::ios::binary | std::ios::trunc);
        output << "ARTNAE_SCENE 1\nentities 0\n";
    }

    Mofai::Scene scene;
    std::string error;
    REQUIRE(scene.LoadFromFile(file, &error));
    REQUIRE(error.empty());
    REQUIRE(scene.GetEntities().empty());

    REQUIRE(scene.SaveToFile(savedFile, &error));
    REQUIRE(error.empty());
    std::ifstream input(savedFile, std::ios::binary);
    std::string signature;
    input >> signature;
    REQUIRE(signature == "MF_SCENE");

    std::filesystem::remove(file, ignored);
    std::filesystem::remove(savedFile, ignored);
}
