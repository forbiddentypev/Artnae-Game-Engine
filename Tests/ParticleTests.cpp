#include <Particles/Particles.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <string>

TEST_CASE("ParticleSystem emits deterministically, applies motion, and honors limits")
{
    Artnae::Scene scene;
    const Artnae::Entity entity = scene.CreateEntity("Emitter");
    scene.GetRegistry().Get<Artnae::Transform>(entity).Position = {2.0f, 3.0f, 0.0f};
    Artnae::ParticleEmitterComponent emitter;
    emitter.EmissionRate = 8.0f;
    emitter.Lifetime = 0.5f;
    emitter.MaxParticles = 3;
    emitter.Velocity = {2.0f, 0.0f, 0.0f};
    emitter.Acceleration = {0.0f, 2.0f, 0.0f};
    scene.GetRegistry().Emplace<Artnae::ParticleEmitterComponent>(entity, emitter);

    Artnae::ParticleSystem particles;
    particles.Update(scene, 0.25f);
    REQUIRE(particles.GetParticles(entity).size() == 2);
    REQUIRE(particles.GetParticles(entity).front().Position.x == Catch::Approx(2.0f));
    particles.Update(scene, 0.25f);
    REQUIRE(particles.GetParticles(entity).size() == 3);
    REQUIRE(particles.GetParticles(entity).front().Age == Catch::Approx(0.25f));
    REQUIRE(particles.GetParticles(entity).front().Position.x == Catch::Approx(2.5f));
    REQUIRE(particles.GetParticles(entity).front().Velocity.y == Catch::Approx(0.5f));

    scene.GetRegistry().Get<Artnae::ParticleEmitterComponent>(entity).Playing = false;
    particles.Update(scene, 0.25f);
    REQUIRE(particles.GetParticles(entity).size() == 1);
    particles.Update(scene, 0.25f);
    REQUIRE(particles.GetParticles(entity).empty());
}

TEST_CASE("ParticleEmitter component serializes with scene state and resets runtime particles")
{
    const auto file = std::filesystem::temp_directory_path() / "artnae_particles.scene";
    Artnae::Scene source;
    const Artnae::Entity entity = source.CreateEntity("Spark");
    Artnae::ParticleEmitterComponent emitter;
    emitter.EmissionRate = 18.0f;
    emitter.Lifetime = 4.0f;
    emitter.Size = 0.3f;
    emitter.MaxParticles = 240;
    emitter.Velocity = {1.0f, 2.0f, 3.0f};
    emitter.StartColor = {0.1f, 0.2f, 0.3f, 1.0f};
    source.GetRegistry().Emplace<Artnae::ParticleEmitterComponent>(entity, emitter);
    Artnae::ParticleSystem::RegisterSerializers();

    std::string error;
    REQUIRE(source.SaveToFile(file, &error));
    Artnae::Scene restored;
    REQUIRE(restored.LoadFromFile(file, &error));
    const auto restoredEntity = restored.FindEntityByName("Spark");
    REQUIRE(restoredEntity.has_value());
    const auto& value = restored.GetRegistry().Get<Artnae::ParticleEmitterComponent>(*restoredEntity);
    REQUIRE(value.EmissionRate == Catch::Approx(emitter.EmissionRate));
    REQUIRE(value.Lifetime == Catch::Approx(emitter.Lifetime));
    REQUIRE(value.MaxParticles == emitter.MaxParticles);
    REQUIRE(value.Velocity.y == Catch::Approx(emitter.Velocity.y));
    REQUIRE(value.StartColor.b == Catch::Approx(emitter.StartColor.b));

    Artnae::ParticleSystem particles;
    particles.Update(restored, 0.25f);
    REQUIRE_FALSE(particles.GetParticles(*restoredEntity).empty());
    REQUIRE(restored.DestroyEntity(*restoredEntity));
    particles.Update(restored, 0.25f);
    REQUIRE(particles.GetParticles(*restoredEntity).empty());

    std::error_code ignored;
    std::filesystem::remove(file, ignored);
    std::filesystem::remove(std::filesystem::path{file.string() + ".bak"}, ignored);
    std::filesystem::remove(std::filesystem::path{file.string() + ".tmp"}, ignored);
}
