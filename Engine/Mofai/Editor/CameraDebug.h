#pragma once

#include <ECS/ECS.h>
#include <Math/Math.h>
#include <Renderer/Renderer.h>
#include <Scene/Components.h>

#include <vector>

namespace Mofai
{
    class Scene;
}

namespace Mofai::Editor
{
    struct CameraDebugLine
    {
        Math::Vector3 Start{0.0f};
        Math::Vector3 End{0.0f};
        RenderColor Color{1.0f, 1.0f, 1.0f, 1.0f};
    };

    // Validates that a CameraComponent and aspect ratio can produce a valid projection/frustum.
    [[nodiscard]] bool IsValidCameraDebugSettings(
        const CameraComponent& camera, float aspectRatio) noexcept;

    // Extracts an orthonormalized rigid basis (unit right/up/forward axes + translation) from a
    // camera's world transform so icons and frustums remain well-formed even if scaled.
    // Returns false when the transform is non-finite or singular.
    [[nodiscard]] bool ComputeCameraBasis(
        const Math::Matrix4& worldTransform, Math::Matrix4& basis) noexcept;

    // Local-space bounding box of the generated editor camera icon (used for viewport picking).
    [[nodiscard]] MeshBounds GetCameraIconLocalBounds() noexcept;

    // Generates an editor-only wireframe camera icon (body, flared lens hood, up indicator, and
    // short forward direction line along -Z) transformed into world space.
    [[nodiscard]] std::vector<CameraDebugLine> BuildCameraIconLines(
        const CameraComponent& camera, const Math::Matrix4& worldTransform, bool selected);

    // Generates the camera frustum wireframe in world space: near plane, far plane, camera-to-near
    // edges, near-to-far edges, and a forward direction arrow along -Z.
    [[nodiscard]] std::vector<CameraDebugLine> BuildCameraFrustumLines(
        const CameraComponent& camera, const Math::Matrix4& worldTransform, float aspectRatio);

    // Collects camera icons for every live CameraComponent in the scene and full frustums for any
    // selected camera entities.
    [[nodiscard]] std::vector<CameraDebugLine> BuildSceneCameraDebugLines(
        const Scene& scene, const std::vector<Entity>& selections, float aspectRatio);
}
