#include "PhysicsWorld.h"

#include <btBulletDynamicsCommon.h>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/matrix_decompose.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/matrix_inverse.hpp>

#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>
#include <set>
#include <utility>

namespace Mofai
{
    namespace
    {
        std::uint64_t Key(Entity e) { return (std::uint64_t(e.GetGeneration()) << 32) | e.GetIndex(); }
        btVector3 ToBullet(Math::Vector3 v) { return {v.x, v.y, v.z}; }
        Math::Vector3 FromBullet(const btVector3& v) { return {v.x(), v.y(), v.z()}; }
        bool Finite(Math::Vector3 v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
        Math::Vector3 Normalized(Math::Vector3 value)
        {
            const float length = std::sqrt(value.x * value.x + value.y * value.y + value.z * value.z);
            if (!std::isfinite(length) || length <= 1.0e-6f)
                return {};
            return value / length;
        }
        bool ValidFactor(Math::Vector3 factor)
        {
            return Finite(factor) && factor.x >= 0.0f && factor.y >= 0.0f && factor.z >= 0.0f;
        }
        bool Decompose(const Math::Matrix4& matrix, Math::Vector3& scale, Math::Quaternion& rotation, Math::Vector3& position)
        {
            Math::Vector3 skew;
            Math::Vector4 perspective;
            return glm::decompose(matrix, scale, rotation, position, skew, perspective) &&
                Finite(scale) && Finite(position) && glm::dot(rotation, rotation) > 0.0f;
        }
        btTransform ToTransform(Math::Vector3 p, Math::Quaternion q)
        {
            q = glm::normalize(q);
            return btTransform(btQuaternion(q.x, q.y, q.z, q.w), ToBullet(p));
        }
        bool Valid(const RigidBodyComponent& body)
        {
            return Finite(body.HalfExtents) && body.HalfExtents.x > 0 && body.HalfExtents.y > 0 &&
                body.HalfExtents.z > 0 && std::isfinite(body.Radius) && body.Radius > 0 &&
                std::isfinite(body.Height) && body.Height > 0 && std::isfinite(body.Mass) && body.Mass >= 0 &&
                std::isfinite(body.Friction) && body.Friction >= 0 &&
                std::isfinite(body.Restitution) && body.Restitution >= 0 && body.Restitution <= 1 &&
                std::isfinite(body.LinearDamping) && body.LinearDamping >= 0 &&
                std::isfinite(body.AngularDamping) && body.AngularDamping >= 0 &&
                ValidFactor(body.LinearFactor) && ValidFactor(body.AngularFactor);
        }

        // Bullet multiplies restitution by default, which makes it impossible for a bouncy
        // body to bounce off a non-bouncy floor. Use the most bouncy body instead.
        btScalar CombineRestitution(const btCollisionObject* body0, const btCollisionObject* body1)
        {
            return std::max(body0->getRestitution(), body1->getRestitution());
        }
    }

    struct PhysicsWorld::Impl
    {
        struct Body
        {
            Entity EntityId;
            RigidBodyComponent Settings;
            Math::Vector3 Scale{1.0f};
            std::unique_ptr<btCollisionShape> Shape;
            std::unique_ptr<btDefaultMotionState> Motion;
            std::unique_ptr<btRigidBody> Rigid;
        };
        struct ContactInfo
        {
            Math::Vector3 Point{0.0f};
            Math::Vector3 Normal{0.0f};
        };
        btDefaultCollisionConfiguration Config;
        btCollisionDispatcher Dispatcher{&Config};
        btDbvtBroadphase Broadphase;
        btSequentialImpulseConstraintSolver Solver;
        btDiscreteDynamicsWorld World{&Dispatcher, &Broadphase, &Solver, &Config};
        std::map<std::uint64_t, Body> Bodies;
        std::map<std::pair<std::uint64_t, std::uint64_t>, ContactInfo> Contacts;
        std::vector<CollisionEvent> Events;
    };

    PhysicsWorld::PhysicsWorld() = default;
    PhysicsWorld::~PhysicsWorld() { Shutdown(); }

    bool PhysicsWorld::Initialize(Math::Vector3 gravity, std::string* error)
    {
        if (error) error->clear();
        if (m_Impl || !Finite(gravity))
        {
            if (error) *error = "Physics is already initialized or gravity is invalid.";
            return false;
        }
        static std::once_flag callbacksOnce;
        std::call_once(callbacksOnce, [] {
            gCalculateCombinedRestitutionCallback = &CombineRestitution;
        });
        m_Impl = std::make_unique<Impl>();
        m_Impl->World.setGravity(ToBullet(gravity));
        RegisterSerializers();
        return true;
    }

    void PhysicsWorld::Shutdown() noexcept
    {
        if (!m_Impl) return;
        for (auto& [key, body] : m_Impl->Bodies)
        {
            (void)key;
            m_Impl->World.removeRigidBody(body.Rigid.get());
        }
        m_Impl.reset();
    }

    bool PhysicsWorld::IsInitialized() const noexcept
    {
        return m_Impl != nullptr;
    }

    void PhysicsWorld::SetGravity(Math::Vector3 gravity)
    {
        if (m_Impl && Finite(gravity)) m_Impl->World.setGravity(ToBullet(gravity));
    }

    Math::Vector3 PhysicsWorld::GetGravity() const noexcept
    {
        return m_Impl ? FromBullet(m_Impl->World.getGravity()) : Math::Vector3{0.0f};
    }

    bool PhysicsWorld::SetLinearVelocity(Entity entity, Math::Vector3 velocity) noexcept
    {
        if (!m_Impl || !Finite(velocity)) return false;
        const auto found = m_Impl->Bodies.find(Key(entity));
        if (found == m_Impl->Bodies.end() || found->second.Settings.Mass <= 0 || found->second.Settings.Kinematic)
            return false;
        // Bullet's linear factor scales forces but not directly assigned velocities,
        // so mask locked axes here to honour the constraint immediately.
        velocity = velocity * found->second.Settings.LinearFactor;
        found->second.Rigid->setLinearVelocity(ToBullet(velocity));
        found->second.Rigid->activate(true);
        return true;
    }

    bool PhysicsWorld::GetLinearVelocity(Entity entity, Math::Vector3& velocity) const noexcept
    {
        if (!m_Impl) return false;
        const auto found = m_Impl->Bodies.find(Key(entity));
        if (found == m_Impl->Bodies.end()) return false;
        velocity = FromBullet(found->second.Rigid->getLinearVelocity());
        return true;
    }

    bool PhysicsWorld::SetAngularVelocity(Entity entity, Math::Vector3 velocity) noexcept
    {
        if (!m_Impl || !Finite(velocity)) return false;
        const auto found = m_Impl->Bodies.find(Key(entity));
        if (found == m_Impl->Bodies.end() || found->second.Settings.Mass <= 0 || found->second.Settings.Kinematic)
            return false;
        velocity = velocity * found->second.Settings.AngularFactor;
        found->second.Rigid->setAngularVelocity(ToBullet(velocity));
        found->second.Rigid->activate(true);
        return true;
    }

    bool PhysicsWorld::GetAngularVelocity(Entity entity, Math::Vector3& velocity) const noexcept
    {
        if (!m_Impl) return false;
        const auto found = m_Impl->Bodies.find(Key(entity));
        if (found == m_Impl->Bodies.end()) return false;
        velocity = FromBullet(found->second.Rigid->getAngularVelocity());
        return true;
    }

    std::size_t PhysicsWorld::GetBodyCount() const noexcept
    {
        return m_Impl ? m_Impl->Bodies.size() : 0;
    }

    const std::vector<CollisionEvent>& PhysicsWorld::GetCollisionEvents() const noexcept
    {
        static const std::vector<CollisionEvent> empty;
        return m_Impl ? m_Impl->Events : empty;
    }

    bool PhysicsWorld::IsValidRigidBody(const RigidBodyComponent& body) noexcept
    {
        return Valid(body);
    }

    bool PhysicsWorld::Step(Scene& scene, float seconds, std::string* error)
    {
        if (error) error->clear();
        if (!m_Impl || !std::isfinite(seconds) || seconds <= 0)
        {
            if (error) *error = "Physics step requires an initialized world and positive timestep.";
            return false;
        }
        auto& state = *m_Impl;
        auto& registry = scene.GetRegistry();
        for (auto it = state.Bodies.begin(); it != state.Bodies.end();)
        {
            if (!registry.IsAlive(it->second.EntityId) || !registry.Has<RigidBodyComponent>(it->second.EntityId))
            {
                state.World.removeRigidBody(it->second.Rigid.get());
                it = state.Bodies.erase(it);
            }
            else ++it;
        }
        bool valid = true;
        registry.Each<Transform, RigidBodyComponent>([&](Entity entity, const Transform&, const RigidBodyComponent& settings) {
            Math::Vector3 scale, position;
            Math::Quaternion rotation;
            if (!Valid(settings) || !Decompose(scene.GetWorldTransform(entity), scale, rotation, position) ||
                scale.x <= 0 || scale.y <= 0 || scale.z <= 0)
            {
                valid = false;
                return;
            }
            const auto key = Key(entity);
            auto it = state.Bodies.find(key);
            if (it != state.Bodies.end() &&
                (it->second.Settings != settings || glm::length(it->second.Scale - scale) > 0.0001f))
            {
                state.World.removeRigidBody(it->second.Rigid.get());
                it = state.Bodies.erase(it);
            }
            if (it == state.Bodies.end())
            {
                Impl::Body body;
                body.EntityId = entity;
                body.Settings = settings;
                body.Scale = scale;
                switch (settings.Shape)
                {
                case ColliderShape::Box: body.Shape = std::make_unique<btBoxShape>(ToBullet(settings.HalfExtents)); break;
                case ColliderShape::Sphere: body.Shape = std::make_unique<btSphereShape>(settings.Radius); break;
                case ColliderShape::Capsule: body.Shape = std::make_unique<btCapsuleShape>(settings.Radius, settings.Height); break;
                default: valid = false; return;
                }
                body.Shape->setLocalScaling(ToBullet(scale));
                body.Motion = std::make_unique<btDefaultMotionState>(ToTransform(position, rotation));
                const float mass = settings.Kinematic ? 0.0f : settings.Mass;
                btVector3 inertia(0,0,0);
                if (mass > 0) body.Shape->calculateLocalInertia(mass, inertia);
                btRigidBody::btRigidBodyConstructionInfo info(mass, body.Motion.get(), body.Shape.get(), inertia);
                info.m_friction = settings.Friction;
                info.m_restitution = settings.Restitution;
                body.Rigid = std::make_unique<btRigidBody>(info);
                body.Rigid->setUserPointer(reinterpret_cast<void*>(static_cast<std::uintptr_t>(key)));
                body.Rigid->setRestitution(settings.Restitution);
                body.Rigid->setDamping(settings.LinearDamping, settings.AngularDamping);
                body.Rigid->setLinearFactor(ToBullet(settings.LinearFactor));
                body.Rigid->setAngularFactor(ToBullet(settings.AngularFactor));
                if (settings.Kinematic)
                {
                    body.Rigid->setCollisionFlags(body.Rigid->getCollisionFlags() | btCollisionObject::CF_KINEMATIC_OBJECT);
                    body.Rigid->setActivationState(DISABLE_DEACTIVATION);
                }
                state.World.addRigidBody(body.Rigid.get(), static_cast<short>(settings.Group), static_cast<short>(settings.Mask));
                it = state.Bodies.emplace(key, std::move(body)).first;
            }
            if (settings.Mass == 0 || settings.Kinematic)
            {
                const btTransform transform = ToTransform(position, rotation);
                it->second.Rigid->setWorldTransform(transform);
                it->second.Motion->setWorldTransform(transform);
                state.World.updateSingleAabb(it->second.Rigid.get());
            }
        });
        if (!valid)
        {
            if (error) *error = "Invalid rigid body settings or world transform.";
            return false;
        }
        state.World.stepSimulation(seconds, 0);
        for (auto& [key, body] : state.Bodies)
        {
            (void)key;
            if (body.Settings.Mass == 0 || body.Settings.Kinematic) continue;
            btTransform world = body.Rigid->getWorldTransform();
            auto& local = registry.Get<Transform>(body.EntityId);
            Math::Vector3 scale, position;
            Math::Quaternion rotation;
            Math::Matrix4 matrix = glm::translate(Math::Matrix4{1}, FromBullet(world.getOrigin()));
            const auto q = world.getRotation();
            matrix *= glm::mat4_cast(Math::Quaternion{q.w(), q.x(), q.y(), q.z()});
            const Entity parent = scene.GetParent(body.EntityId);
            if (parent) matrix = glm::inverse(scene.GetWorldTransform(parent)) * matrix;
            if (Decompose(matrix, scale, rotation, position))
            {
                local.Position = position;
                local.Rotation = glm::normalize(rotation);
            }
        }
        std::map<std::pair<std::uint64_t, std::uint64_t>, Impl::ContactInfo> contacts;
        for (int i = 0; i < state.Dispatcher.getNumManifolds(); ++i)
        {
            const auto* manifold = state.Dispatcher.getManifoldByIndexInternal(i);
            const auto keyA = static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(
                manifold->getBody0()->getUserPointer()));
            const auto keyB = static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(
                manifold->getBody1()->getUserPointer()));
            if (keyA == keyB)
                continue;
            const auto pair = std::minmax(keyA, keyB);
            Math::Vector3 pointSum{0.0f};
            Math::Vector3 normalSum{0.0f};
            int touching = 0;
            for (int j = 0; j < manifold->getNumContacts(); ++j)
            {
                const btManifoldPoint& contact = manifold->getContactPoint(j);
                if (contact.getDistance() > 0)
                    continue;
                pointSum += (FromBullet(contact.getPositionWorldOnA()) +
                    FromBullet(contact.getPositionWorldOnB())) * 0.5f;
                // Bullet stores the normal pointing from body B to body A. Flip it into
                // canonical First -> Second order where First has the lower entity key.
                const Math::Vector3 normalBtoA = FromBullet(contact.m_normalWorldOnB);
                normalSum += keyA == pair.first ? -normalBtoA : normalBtoA;
                ++touching;
            }
            if (touching == 0)
                continue;
            Impl::ContactInfo info;
            info.Point = pointSum / static_cast<float>(touching);
            info.Normal = Normalized(normalSum);
            contacts[pair] = info;
        }
        state.Events.clear();
        auto emit = [&](const auto& pair, bool began, const Impl::ContactInfo& contact) {
            const auto a = state.Bodies.find(pair.first), b = state.Bodies.find(pair.second);
            if (a != state.Bodies.end() && b != state.Bodies.end())
                state.Events.push_back({a->second.EntityId, b->second.EntityId, began,
                    contact.Point, contact.Normal});
        };
        for (const auto& [pair, contact] : contacts)
            if (!state.Contacts.contains(pair))
                emit(pair, true, contact);
        for (const auto& [pair, contact] : state.Contacts)
            if (!contacts.contains(pair))
                emit(pair, false, contact);
        state.Contacts = std::move(contacts);
        return true;
    }

    void PhysicsWorld::RegisterSerializers()
    {
        RegisterComponentSerializer(MakeComponentSerializer<RigidBodyComponent>("RigidBody", 1,
            [](const auto& b, ComponentWriter& w, std::string&) {
                w.Int("shape", static_cast<int>(b.Shape)); w.Vector3("extents", b.HalfExtents);
                w.Float("radius", b.Radius); w.Float("height", b.Height); w.Float("mass", b.Mass);
                w.Float("friction", b.Friction); w.Int("group", b.Group); w.Int("mask", b.Mask);
                w.Bool("kinematic", b.Kinematic);
                w.Float("restitution", b.Restitution);
                w.Float("linearDamping", b.LinearDamping);
                w.Float("angularDamping", b.AngularDamping);
                w.Vector3("linearFactor", b.LinearFactor);
                w.Vector3("angularFactor", b.AngularFactor);
                return true;
            },
            [](auto& b, const ComponentReader& r, std::string& error) {
                int shape;
                if (!r.Int("shape", shape) || shape < 0 || shape > 2 || !r.Vector3("extents", b.HalfExtents) ||
                    !r.Float("radius", b.Radius) || !r.Float("height", b.Height) || !r.Float("mass", b.Mass) ||
                    !r.Float("friction", b.Friction) || !r.Int("group", b.Group) || !r.Int("mask", b.Mask) ||
                    !r.Bool("kinematic", b.Kinematic))
                    return false;
                // Fields appended after the original rigid body format are optional so
                // scenes authored before they existed still load with sensible defaults.
                if (r.Has("restitution") && !r.Float("restitution", b.Restitution)) return false;
                if (r.Has("linearDamping") && !r.Float("linearDamping", b.LinearDamping)) return false;
                if (r.Has("angularDamping") && !r.Float("angularDamping", b.AngularDamping)) return false;
                if (r.Has("linearFactor") && !r.Vector3("linearFactor", b.LinearFactor)) return false;
                if (r.Has("angularFactor") && !r.Vector3("angularFactor", b.AngularFactor)) return false;
                if (!r.Finish(error)) return false;
                b.Shape = static_cast<ColliderShape>(shape);
                if (!Valid(b)) { error = "Invalid rigid body parameters."; return false; }
                return true;
            }));
    }
}
