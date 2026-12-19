#pragma once

#include "EditorCamera.h"

#include <ECS/ECS.h>
#include <Renderer/Renderer.h>

#include <span>
#include <vector>

namespace Artnae
{
    class Scene;
}

namespace Artnae::Editor
{
    struct ViewportPickCandidate
    {
        Entity EntityId;
        Math::Matrix4 WorldTransform{1.0f};
        MeshBounds LocalBounds;
        bool Visible = true;
    };

    struct ViewportPickHit
    {
        Entity EntityId;
        float Distance = 0.0f;
    };

    // Bounds are tested in local space. Distance is measured along the normalized world ray.
    [[nodiscard]] ViewportPickHit PickViewport(
        const CameraRay& ray, std::span<const ViewportPickCandidate> candidates) noexcept;
    [[nodiscard]] std::vector<ViewportPickCandidate> BuildViewportPickCandidates(
        const Scene& scene, const Renderer& renderer);
}
