#pragma once

#include <Math/Math.h>
#include <Scene/Scene.h>

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace Artnae
{
    struct ParticleEmitterComponent
    {
        float EmissionRate = 12.0f;
        float Lifetime = 2.0f;
        float Size = 0.15f;
        std::uint32_t MaxParticles = 128;
        Math::Vector3 Velocity{0.0f, 1.0f, 0.0f};
        Math::Vector3 Acceleration{0.0f, -0.5f, 0.0f};
        Math::Vector4 StartColor{1.0f, 0.55f, 0.15f, 1.0f};
        Math::Vector4 EndColor{0.25f, 0.55f, 1.0f, 0.0f};
        bool Playing = true;
    };

    struct Particle
    {
        Math::Vector3 Position{};
        Math::Vector3 Velocity{};
        Math::Vector4 Color{1.0f};
        float Age = 0.0f;
        float Lifetime = 1.0f;
        float Size = 0.1f;
    };

    // Deterministic CPU emitter simulation shared by runtime scenes and editor previews.
    class ParticleSystem final
    {
    public:
        static void RegisterSerializers();
        void Update(Scene& scene, float deltaSeconds);
        void Reset() noexcept { m_Emitters.clear(); }
        [[nodiscard]] const std::vector<Particle>& GetParticles(Entity emitter) const noexcept;

    private:
        struct EmitterState
        {
            float SpawnFraction = 0.0f;
            std::vector<Particle> Particles;
        };
        std::unordered_map<std::uint64_t, EmitterState> m_Emitters;
    };
}
