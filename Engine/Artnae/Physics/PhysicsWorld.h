#pragma once

#include <Scene/Scene.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace Artnae
{
    enum class ColliderShape { Box, Sphere, Capsule };

    struct RigidBodyComponent
    {
        ColliderShape Shape = ColliderShape::Box;
        Math::Vector3 HalfExtents{0.5f};
        float Radius = 0.5f;
        float Height = 1.0f;
        float Mass = 1.0f;
        float Friction = 0.5f;
        std::uint16_t Group = 1;
        std::uint16_t Mask = 0xffff;
        bool Kinematic = false;
        friend bool operator==(const RigidBodyComponent&, const RigidBodyComponent&) = default;
    };

    struct CollisionEvent
    {
        Entity First;
        Entity Second;
        bool Began = true;
    };

    // Owns Bullet objects. Step synchronizes scene transforms and emits contact transitions.
    class PhysicsWorld
    {
    public:
        PhysicsWorld();
        ~PhysicsWorld();
        PhysicsWorld(const PhysicsWorld&) = delete;
        PhysicsWorld& operator=(const PhysicsWorld&) = delete;
        bool Initialize(Math::Vector3 gravity = {0, -9.81f, 0}, std::string* error = nullptr);
        void Shutdown() noexcept;
        void SetGravity(Math::Vector3 gravity);
        bool Step(Scene& scene, float seconds, std::string* error = nullptr);
        bool SetLinearVelocity(Entity entity, Math::Vector3 velocity) noexcept;
        bool GetLinearVelocity(Entity entity, Math::Vector3& velocity) const noexcept;
        [[nodiscard]] const std::vector<CollisionEvent>& GetCollisionEvents() const noexcept;
        static void RegisterSerializers();
    private:
        struct Impl;
        std::unique_ptr<Impl> m_Impl;
    };
}
