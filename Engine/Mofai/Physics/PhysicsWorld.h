#pragma once

#include <Scene/Scene.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace Mofai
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
        // Colliding bodies use the larger of their two restitution values.
        float Restitution = 0.0f;
        float LinearDamping = 0.0f;
        float AngularDamping = 0.0f;
        // Per-axis factors. Zero locks the axis; one leaves it free.
        Math::Vector3 LinearFactor{1.0f, 1.0f, 1.0f};
        Math::Vector3 AngularFactor{1.0f, 1.0f, 1.0f};
        friend bool operator==(const RigidBodyComponent&, const RigidBodyComponent&) = default;
    };

    struct CollisionEvent
    {
        Entity First;
        Entity Second;
        bool Began = true;
        // World-space contact position and unit normal pointing from First toward Second.
        Math::Vector3 Point{0.0f};
        Math::Vector3 Normal{0.0f};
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
        [[nodiscard]] bool IsInitialized() const noexcept;
        void SetGravity(Math::Vector3 gravity);
        [[nodiscard]] Math::Vector3 GetGravity() const noexcept;
        bool Step(Scene& scene, float seconds, std::string* error = nullptr);
        bool SetLinearVelocity(Entity entity, Math::Vector3 velocity) noexcept;
        bool GetLinearVelocity(Entity entity, Math::Vector3& velocity) const noexcept;
        bool SetAngularVelocity(Entity entity, Math::Vector3 velocity) noexcept;
        bool GetAngularVelocity(Entity entity, Math::Vector3& velocity) const noexcept;
        [[nodiscard]] std::size_t GetBodyCount() const noexcept;
        [[nodiscard]] const std::vector<CollisionEvent>& GetCollisionEvents() const noexcept;
        [[nodiscard]] static bool IsValidRigidBody(const RigidBodyComponent& body) noexcept;
        static void RegisterSerializers();
    private:
        struct Impl;
        std::unique_ptr<Impl> m_Impl;
    };
}
