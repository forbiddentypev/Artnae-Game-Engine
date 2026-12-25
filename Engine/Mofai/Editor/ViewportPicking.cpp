#include "ViewportPicking.h"

#include "CameraDebug.h"
#include "TransformMath.h"

#include <Scene/Scene.h>

#include <algorithm>
#include <cmath>
#include <limits>

namespace Mofai::Editor
{
    namespace
    {
        bool Finite(const Math::Vector3& value) noexcept
        {
            return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
        }

        bool Finite(const Math::Matrix4& value) noexcept
        {
            for (int column = 0; column < 4; ++column)
                for (int row = 0; row < 4; ++row)
                    if (!std::isfinite(value[column][row]))
                        return false;
            return true;
        }

        bool Intersect(
            const CameraRay& ray, const ViewportPickCandidate& candidate, float& distance) noexcept
        {
            const auto& world = candidate.WorldTransform;
            const auto& bounds = candidate.LocalBounds;
            if (!candidate.EntityId || !candidate.Visible || !Finite(world) ||
                !Finite(bounds.Min) || !Finite(bounds.Max) ||
                glm::any(glm::greaterThan(bounds.Min, bounds.Max)) ||
                std::abs(world[0][3]) > 1e-5f || std::abs(world[1][3]) > 1e-5f ||
                std::abs(world[2][3]) > 1e-5f || std::abs(world[3][3] - 1.0f) > 1e-5f)
                return false;

            const Math::Vector3 x{world[0]}, y{world[1]}, z{world[2]};
            const float volume = glm::length(x) * glm::length(y) * glm::length(z);
            const float determinant = glm::dot(x, glm::cross(y, z));
            if (!std::isfinite(volume) || !std::isfinite(determinant) ||
                volume <= 0.0f || std::abs(determinant) <= volume * 1e-6f)
                return false;
            const auto inverse = glm::inverse(world);
            if (!Finite(inverse))
                return false;

            // Do not normalize the local direction. Its parameter remains world distance.
            const Math::Vector3 origin{inverse * Math::Vector4{ray.Origin, 1.0f}};
            const Math::Vector3 direction{inverse * Math::Vector4{ray.Direction, 0.0f}};
            if (!Finite(origin) || !Finite(direction))
                return false;

            float nearDistance = -std::numeric_limits<float>::infinity();
            float farDistance = std::numeric_limits<float>::infinity();
            for (int axis = 0; axis < 3; ++axis)
            {
                if (std::abs(direction[axis]) < 1e-12f)
                {
                    if (origin[axis] < bounds.Min[axis] || origin[axis] > bounds.Max[axis])
                        return false;
                    continue;
                }
                float first = (bounds.Min[axis] - origin[axis]) / direction[axis];
                float last = (bounds.Max[axis] - origin[axis]) / direction[axis];
                if (first > last)
                    std::swap(first, last);
                nearDistance = std::max(nearDistance, first);
                farDistance = std::min(farDistance, last);
                if (nearDistance > farDistance)
                    return false;
            }
            // A ray starting inside a box hits its exit surface.
            distance = nearDistance > 0.0f ? nearDistance : farDistance;
            return std::isfinite(distance) && distance > 0.0f;
        }
    }

    ViewportPickHit PickViewport(const CameraRay& ray, std::span<const ViewportPickCandidate> candidates) noexcept
    {
        ViewportPickHit hit;
        const float length = glm::length(ray.Direction);
        if (!Finite(ray.Origin) || !Finite(ray.Direction) || !std::isfinite(length) || length < 1e-8f)
            return hit;
        const CameraRay normalized{ray.Origin, ray.Direction / length};
        for (const auto& candidate : candidates)
        {
            float distance = 0.0f;
            if (Intersect(normalized, candidate, distance) &&
                (!hit.EntityId || distance < hit.Distance ||
                    (distance == hit.Distance && candidate.EntityId.GetIndex() < hit.EntityId.GetIndex())))
                hit = {candidate.EntityId, distance};
        }
        return hit;
    }

    std::vector<ViewportPickCandidate> BuildViewportPickCandidates(const Scene& scene, const Renderer& renderer)
    {
        std::vector<ViewportPickCandidate> candidates;
        scene.GetRegistry().Each<Transform, MeshRenderer>(
            [&](Entity entity, const Transform&, const MeshRenderer& mesh) {
                MeshBounds bounds;
                Math::Matrix4 world;
                if (mesh.Visible && renderer.GetMeshBounds(mesh.Mesh, bounds) &&
                    TransformMath::GetWorldMatrix(scene, entity, world))
                    candidates.push_back({entity, world, bounds});
            });
        const MeshBounds cameraBounds = GetCameraIconLocalBounds();
        scene.GetRegistry().Each<Transform, CameraComponent>(
            [&](Entity entity, const Transform&, const CameraComponent&) {
                Math::Matrix4 world;
                Math::Matrix4 basis;
                if (TransformMath::GetWorldMatrix(scene, entity, world) &&
                    ComputeCameraBasis(world, basis))
                    candidates.push_back({entity, basis, cameraBounds});
            });
        return candidates;
    }
}
