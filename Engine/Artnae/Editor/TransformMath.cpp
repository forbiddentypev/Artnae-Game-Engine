#include "TransformMath.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

namespace Artnae::Editor::TransformMath
{
    namespace
    {
        constexpr float MinimumScale = 1e-6f;
        constexpr float BasisTolerance = 1e-4f;

        bool Finite(const Math::Vector3& v) noexcept
        {
            return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
        }

        bool Finite(const Math::Quaternion& q) noexcept
        {
            return std::isfinite(q.w) && std::isfinite(q.x) &&
                std::isfinite(q.y) && std::isfinite(q.z);
        }

        bool Finite(const Math::Matrix4& matrix) noexcept
        {
            for (int column = 0; column < 4; ++column)
                for (int row = 0; row < 4; ++row)
                    if (!std::isfinite(matrix[column][row]))
                        return false;
            return true;
        }

        bool Normalize(const Math::Quaternion& value, Math::Quaternion& result) noexcept
        {
            if (!Finite(value))
                return false;
            const float length = glm::length(value);
            if (!std::isfinite(length) || length < MinimumScale)
                return false;
            result = value / length;
            return Finite(result);
        }

        bool InvertAffine(const Math::Matrix4& matrix, Math::Matrix4& inverse) noexcept
        {
            if (!Finite(matrix) || std::abs(matrix[0][3]) > BasisTolerance ||
                std::abs(matrix[1][3]) > BasisTolerance || std::abs(matrix[2][3]) > BasisTolerance ||
                std::abs(matrix[3][3] - 1.0f) > BasisTolerance)
                return false;
            const Math::Vector3 x{matrix[0]}, y{matrix[1]}, z{matrix[2]};
            const float volume = glm::length(x) * glm::length(y) * glm::length(z);
            const float determinant = glm::dot(x, glm::cross(y, z));
            if (!std::isfinite(volume) || !std::isfinite(determinant) ||
                volume <= 0.0f || std::abs(determinant) <= volume * 1e-6f ||
                glm::length(x) < MinimumScale || glm::length(y) < MinimumScale || glm::length(z) < MinimumScale)
                return false;
            inverse = glm::inverse(matrix);
            return Finite(inverse);
        }

        bool Commit(const Transform& candidate, Transform& result) noexcept
        {
            if (!IsValid(candidate))
                return false;
            result = candidate;
            return true;
        }
    }

    bool IsValid(const Transform& transform) noexcept
    {
        Math::Quaternion normalized;
        return Finite(transform.Position) && Finite(transform.Scale) &&
            std::abs(transform.Scale.x) >= MinimumScale && std::abs(transform.Scale.y) >= MinimumScale &&
            std::abs(transform.Scale.z) >= MinimumScale &&
            Normalize(transform.Rotation, normalized) &&
            std::abs(glm::length(transform.Rotation) - 1.0f) <= BasisTolerance;
    }

    bool Decompose(const Math::Matrix4& matrix, Transform& result) noexcept
    {
        Math::Matrix4 inverse;
        if (!InvertAffine(matrix, inverse))
            return false;

        Math::Vector3 x{matrix[0]}, y{matrix[1]}, z{matrix[2]};
        Transform candidate;
        candidate.Position = Math::Vector3{matrix[3]};
        candidate.Scale = {glm::length(x), glm::length(y), glm::length(z)};
        x /= candidate.Scale.x;
        y /= candidate.Scale.y;
        z /= candidate.Scale.z;
        // A TRS cannot represent shear. Reject it instead of approximating it silently.
        if (std::abs(glm::dot(x, y)) > BasisTolerance ||
            std::abs(glm::dot(x, z)) > BasisTolerance ||
            std::abs(glm::dot(y, z)) > BasisTolerance)
            return false;
        if (glm::dot(x, glm::cross(y, z)) < 0.0f)
        {
            z = -z;
            candidate.Scale.z = -candidate.Scale.z;
        }
        if (!Normalize(glm::quat_cast(Math::Matrix3{x, y, z}), candidate.Rotation))
            return false;
        return Commit(candidate, result);
    }

    bool GetWorldMatrix(const Scene& scene, Entity entity, Math::Matrix4& result)
    {
        const auto& registry = scene.GetRegistry();
        if (!registry.IsAlive(entity) || !registry.Has<Transform>(entity))
            return false;
        try
        {
            const auto world = scene.GetWorldTransform(entity);
            if (!Finite(world))
                return false;
            result = world;
            return true;
        }
        catch (const std::exception&)
        {
            return false;
        }
    }

    bool WorldToLocal(const Math::Matrix4& parentWorld, const Math::Matrix4& world, Transform& result) noexcept
    {
        Math::Matrix4 inverse;
        return Finite(world) && InvertAffine(parentWorld, inverse) && Decompose(inverse * world, result);
    }

    bool Capture(const Scene& scene, Entity entity, Snapshot& result)
    {
        const auto& registry = scene.GetRegistry();
        if (!registry.IsAlive(entity) || !registry.Has<Transform>(entity))
            return false;
        Snapshot candidate;
        candidate.EntityId = entity;
        candidate.Parent = scene.GetParent(entity);
        candidate.InitialLocal = registry.Get<Transform>(entity);
        if (!IsValid(candidate.InitialLocal) ||
            (candidate.Parent && !GetWorldMatrix(scene, candidate.Parent, candidate.ParentWorld)) ||
            !GetWorldMatrix(scene, entity, candidate.InitialWorld))
            return false;
        Math::Matrix4 inverse;
        if (!InvertAffine(candidate.ParentWorld, inverse))
            return false;
        result = candidate;
        return true;
    }

    bool Restore(Scene& scene, const Snapshot& snapshot) noexcept
    {
        auto& registry = scene.GetRegistry();
        if (!registry.IsAlive(snapshot.EntityId) || !registry.Has<Transform>(snapshot.EntityId) ||
            scene.GetParent(snapshot.EntityId) != snapshot.Parent || !IsValid(snapshot.InitialLocal))
            return false;
        registry.Get<Transform>(snapshot.EntityId) = snapshot.InitialLocal;
        return true;
    }

    bool SetWorldPosition(const Snapshot& snapshot, const Math::Vector3& position, Transform& result) noexcept
    {
        Math::Matrix4 inverse;
        if (!Finite(position) || !IsValid(snapshot.InitialLocal) || !InvertAffine(snapshot.ParentWorld, inverse))
            return false;
        Transform candidate = snapshot.InitialLocal;
        candidate.Position = Math::Vector3{inverse * Math::Vector4{position, 1.0f}};
        return Commit(candidate, result);
    }

    bool RotateWorld(
        const Snapshot& snapshot, const Math::Quaternion& delta, const Math::Vector3& pivot, Transform& result) noexcept
    {
        Math::Quaternion rotation;
        Transform parent;
        if (!Finite(pivot) || !IsValid(snapshot.InitialLocal) || !Normalize(delta, rotation) ||
            !Decompose(snapshot.ParentWorld, parent))
            return false;
        const float scale = parent.Scale.x;
        if (parent.Scale.z <= 0.0f ||
            std::abs(parent.Scale.y - scale) > BasisTolerance * scale ||
            std::abs(parent.Scale.z - scale) > BasisTolerance * scale)
            return false;
        const Math::Vector3 initialPosition{snapshot.InitialWorld[3]};
        const Math::Vector3 position = pivot + rotation * (initialPosition - pivot);
        Transform candidate;
        if (!SetWorldPosition(snapshot, position, candidate))
            return false;
        if (!Normalize(glm::inverse(parent.Rotation) * rotation * parent.Rotation *
            snapshot.InitialLocal.Rotation, candidate.Rotation))
            return false;
        return Commit(candidate, result);
    }

    bool ScaleWorld(
        const Snapshot& snapshot, const Math::Vector3& factors, const Math::Vector3& pivot, Transform& result) noexcept
    {
        if (!Finite(factors) || !Finite(pivot) || !IsValid(snapshot.InitialLocal))
            return false;
        const Math::Matrix4 identity{1.0f};
        const auto target = glm::translate(identity, pivot) * glm::scale(identity, factors) *
            glm::translate(identity, -pivot) * snapshot.InitialWorld;
        return WorldToLocal(snapshot.ParentWorld, target, result);
    }

    bool TranslateLocal(const Transform& initial, const Math::Vector3& delta, Transform& result) noexcept
    {
        if (!IsValid(initial) || !Finite(delta))
            return false;
        Transform candidate = initial;
        candidate.Position += initial.Rotation * delta;
        return Commit(candidate, result);
    }

    bool RotateLocal(const Transform& initial, const Math::Quaternion& delta, Transform& result) noexcept
    {
        Math::Quaternion rotation;
        if (!IsValid(initial) || !Normalize(delta, rotation))
            return false;
        Transform candidate = initial;
        if (!Normalize(initial.Rotation * rotation, candidate.Rotation))
            return false;
        return Commit(candidate, result);
    }

    bool ScaleLocal(const Transform& initial, const Math::Vector3& factors, Transform& result) noexcept
    {
        if (!IsValid(initial) || !Finite(factors))
            return false;
        Transform candidate = initial;
        candidate.Scale *= factors;
        return Commit(candidate, result);
    }
}
