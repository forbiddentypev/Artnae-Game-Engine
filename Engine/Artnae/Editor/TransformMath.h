#pragma once

#include <Scene/Scene.h>

namespace Artnae::Editor::TransformMath
{
    // A drag uses the same parent and local pose for every total delta.
    struct Snapshot
    {
        Entity EntityId;
        Entity Parent;
        Transform InitialLocal;
        Math::Matrix4 ParentWorld{1.0f};
        Math::Matrix4 InitialWorld{1.0f};
    };

    [[nodiscard]] bool IsValid(const Transform& transform) noexcept;
    // Decomposition rejects shear and singular matrices. Reflections use a negative Z scale.
    [[nodiscard]] bool Decompose(const Math::Matrix4& matrix, Transform& result) noexcept;
    [[nodiscard]] bool GetWorldMatrix(const Scene& scene, Entity entity, Math::Matrix4& result);
    [[nodiscard]] bool WorldToLocal(
        const Math::Matrix4& parentWorld, const Math::Matrix4& world, Transform& result) noexcept;
    [[nodiscard]] bool Capture(const Scene& scene, Entity entity, Snapshot& result);
    [[nodiscard]] bool Restore(Scene& scene, const Snapshot& snapshot) noexcept;

    [[nodiscard]] bool SetWorldPosition(
        const Snapshot& snapshot, const Math::Vector3& position, Transform& result) noexcept;
    // World rotation requires a rigid or uniformly scaled, non-reflected parent.
    [[nodiscard]] bool RotateWorld(
        const Snapshot& snapshot, const Math::Quaternion& delta,
        const Math::Vector3& pivot, Transform& result) noexcept;
    // Factors are in world axes. Returns false if the resulting local matrix contains shear.
    [[nodiscard]] bool ScaleWorld(
        const Snapshot& snapshot, const Math::Vector3& factors,
        const Math::Vector3& pivot, Transform& result) noexcept;

    // Local translation follows the entity's rotation in parent space.
    [[nodiscard]] bool TranslateLocal(
        const Transform& initial, const Math::Vector3& delta, Transform& result) noexcept;
    [[nodiscard]] bool RotateLocal(
        const Transform& initial, const Math::Quaternion& delta, Transform& result) noexcept;
    [[nodiscard]] bool ScaleLocal(
        const Transform& initial, const Math::Vector3& factors, Transform& result) noexcept;
}
