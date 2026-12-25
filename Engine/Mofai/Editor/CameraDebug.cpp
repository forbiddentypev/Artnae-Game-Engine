#include "CameraDebug.h"

#include <Scene/Scene.h>

#include <algorithm>
#include <cmath>

namespace Mofai::Editor
{
    namespace
    {
        constexpr RenderColor PrimaryIconColor{0.98f, 0.80f, 0.25f, 0.95f};
        constexpr RenderColor SecondaryIconColor{0.76f, 0.82f, 0.90f, 0.88f};
        constexpr RenderColor SelectedPrimaryIconColor{1.0f, 0.88f, 0.35f, 1.0f};
        constexpr RenderColor SelectedIconColor{0.35f, 0.86f, 1.0f, 1.0f};
        constexpr RenderColor NearPlaneColor{0.35f, 0.86f, 1.0f, 1.0f};
        constexpr RenderColor PrimaryNearPlaneColor{1.0f, 0.84f, 0.30f, 1.0f};
        constexpr RenderColor FrustumEdgeColor{0.92f, 0.95f, 1.0f, 0.82f};
        constexpr RenderColor FarPlaneColor{0.78f, 0.86f, 0.96f, 0.62f};
        constexpr RenderColor ForwardArrowColor{0.30f, 0.92f, 1.0f, 1.0f};
        constexpr RenderColor PrimaryForwardArrowColor{1.0f, 0.86f, 0.28f, 1.0f};

        bool IsFinite(const Math::Vector3& value) noexcept
        {
            return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
        }

        bool IsFinite(const Math::Matrix4& matrix) noexcept
        {
            for (int column = 0; column < 4; ++column)
                for (int row = 0; row < 4; ++row)
                    if (!std::isfinite(matrix[column][row]))
                        return false;
            return true;
        }

        Math::Vector3 TransformPoint(const Math::Matrix4& matrix, const Math::Vector3& point) noexcept
        {
            return Math::Vector3{matrix * Math::Vector4{point, 1.0f}};
        }

        void AddLine(std::vector<CameraDebugLine>& lines, const Math::Matrix4& world,
            const Math::Vector3& start, const Math::Vector3& end, const RenderColor& color)
        {
            const Math::Vector3 a = TransformPoint(world, start);
            const Math::Vector3 b = TransformPoint(world, end);
            if (IsFinite(a) && IsFinite(b))
                lines.push_back({a, b, color});
        }

        void AddRect(std::vector<CameraDebugLine>& lines, const Math::Matrix4& world,
            const Math::Vector3 (&corners)[4], const RenderColor& color)
        {
            AddLine(lines, world, corners[0], corners[1], color);
            AddLine(lines, world, corners[1], corners[2], color);
            AddLine(lines, world, corners[2], corners[3], color);
            AddLine(lines, world, corners[3], corners[0], color);
        }

        bool IsSelected(Entity entity, const std::vector<Entity>& selections) noexcept
        {
            return std::find(selections.begin(), selections.end(), entity) != selections.end();
        }
    }

    bool IsValidCameraDebugSettings(const CameraComponent& camera, float aspectRatio) noexcept
    {
        if (!std::isfinite(aspectRatio) || aspectRatio <= 0.0f)
            return false;
        if (!std::isfinite(camera.NearPlane) || !std::isfinite(camera.FarPlane) ||
            camera.NearPlane <= 0.0f || camera.FarPlane <= camera.NearPlane)
            return false;
        if (camera.Orthographic)
            return std::isfinite(camera.OrthographicHeight) && camera.OrthographicHeight > 0.0f;
        return std::isfinite(camera.VerticalFovDegrees) &&
            camera.VerticalFovDegrees > 0.0f && camera.VerticalFovDegrees < 180.0f;
    }

    bool ComputeCameraBasis(const Math::Matrix4& worldTransform, Math::Matrix4& basis) noexcept
    {
        if (!IsFinite(worldTransform))
            return false;
        Math::Vector3 right{worldTransform[0]};
        Math::Vector3 up{worldTransform[1]};
        Math::Vector3 back{worldTransform[2]};
        const Math::Vector3 position{worldTransform[3]};
        const float lenR = glm::length(right);
        const float lenU = glm::length(up);
        const float lenB = glm::length(back);
        if (!std::isfinite(lenR) || !std::isfinite(lenU) || !std::isfinite(lenB) ||
            lenR < 1e-6f || lenU < 1e-6f || lenB < 1e-6f)
            return false;
        right /= lenR;
        up /= lenU;
        back /= lenB;

        // Re-orthogonalize to ensure a clean right-handed camera frame even under shear.
        up = up - right * glm::dot(up, right);
        const float upNorm = glm::length(up);
        if (!std::isfinite(upNorm) || upNorm < 1e-6f)
            return false;
        up /= upNorm;
        back = glm::cross(right, up);
        const float backNorm = glm::length(back);
        if (!std::isfinite(backNorm) || backNorm < 1e-6f)
            return false;
        back /= backNorm;

        basis = Math::Matrix4{1.0f};
        basis[0] = Math::Vector4{right, 0.0f};
        basis[1] = Math::Vector4{up, 0.0f};
        basis[2] = Math::Vector4{back, 0.0f};
        basis[3] = Math::Vector4{position, 1.0f};
        return true;
    }

    MeshBounds GetCameraIconLocalBounds() noexcept
    {
        return {
            Math::Vector3{-0.24f, -0.18f, -0.36f},
            Math::Vector3{ 0.24f,  0.34f,  0.30f}
        };
    }

    std::vector<CameraDebugLine> BuildCameraIconLines(
        const CameraComponent& camera, const Math::Matrix4& worldTransform, bool selected)
    {
        std::vector<CameraDebugLine> lines;
        Math::Matrix4 basis{1.0f};
        if (!ComputeCameraBasis(worldTransform, basis))
            return lines;

        const RenderColor color = selected
            ? (camera.Primary ? SelectedPrimaryIconColor : SelectedIconColor)
            : (camera.Primary ? PrimaryIconColor : SecondaryIconColor);

        // Camera body box (rear at +Z, front facing -Z).
        constexpr float bx = 0.16f;
        constexpr float by = 0.11f;
        constexpr float bFront = -0.12f;
        constexpr float bBack = 0.28f;
        const Math::Vector3 bodyBack[4] = {
            {-bx, -by, bBack}, { bx, -by, bBack}, { bx,  by, bBack}, {-bx,  by, bBack}
        };
        const Math::Vector3 bodyFront[4] = {
            {-bx, -by, bFront}, { bx, -by, bFront}, { bx,  by, bFront}, {-bx,  by, bFront}
        };
        AddRect(lines, basis, bodyBack, color);
        AddRect(lines, basis, bodyFront, color);
        for (int i = 0; i < 4; ++i)
            AddLine(lines, basis, bodyBack[i], bodyFront[i], color);

        // Flared lens hood extending forward along -Z.
        constexpr float lx = 0.22f;
        constexpr float ly = 0.15f;
        constexpr float lFront = -0.34f;
        const Math::Vector3 lensBase[4] = {
            {-0.09f, -0.07f, bFront}, { 0.09f, -0.07f, bFront},
            { 0.09f,  0.07f, bFront}, {-0.09f,  0.07f, bFront}
        };
        const Math::Vector3 lensFront[4] = {
            {-lx, -ly, lFront}, { lx, -ly, lFront}, { lx,  ly, lFront}, {-lx,  ly, lFront}
        };
        AddRect(lines, basis, lensFront, color);
        for (int i = 0; i < 4; ++i)
            AddLine(lines, basis, lensBase[i], lensFront[i], color);

        // Upright triangle indicator on top of the front lens edge so +Y orientation is clear.
        const Math::Vector3 triLeft{-0.11f, ly + 0.04f, lFront};
        const Math::Vector3 triRight{0.11f, ly + 0.04f, lFront};
        const Math::Vector3 triTop{0.0f, ly + 0.17f, lFront};
        AddLine(lines, basis, triLeft, triRight, color);
        AddLine(lines, basis, triRight, triTop, color);
        AddLine(lines, basis, triTop, triLeft, color);

        // Short forward direction indicator for quick aiming even when unselected.
        const RenderColor forwardColor = camera.Primary ? PrimaryForwardArrowColor : ForwardArrowColor;
        const float shaftEnd = selected ? -0.95f : -0.70f;
        AddLine(lines, basis, {0.0f, 0.0f, lFront}, {0.0f, 0.0f, shaftEnd}, forwardColor);
        AddLine(lines, basis, {0.0f, 0.0f, shaftEnd}, {-0.06f, 0.0f, shaftEnd + 0.12f}, forwardColor);
        AddLine(lines, basis, {0.0f, 0.0f, shaftEnd}, { 0.06f, 0.0f, shaftEnd + 0.12f}, forwardColor);

        return lines;
    }

    std::vector<CameraDebugLine> BuildCameraFrustumLines(
        const CameraComponent& camera, const Math::Matrix4& worldTransform, float aspectRatio)
    {
        std::vector<CameraDebugLine> lines;
        if (!IsValidCameraDebugSettings(camera, aspectRatio))
            return lines;
        Math::Matrix4 basis{1.0f};
        if (!ComputeCameraBasis(worldTransform, basis))
            return lines;

        const float nearZ = -camera.NearPlane;
        const float farZ = -camera.FarPlane;
        float nearHalfH = 0.0f;
        float farHalfH = 0.0f;
        if (camera.Orthographic)
        {
            nearHalfH = camera.OrthographicHeight * 0.5f;
            farHalfH = nearHalfH;
        }
        else
        {
            const float tanHalfFov = std::tan(glm::radians(camera.VerticalFovDegrees) * 0.5f);
            nearHalfH = camera.NearPlane * tanHalfFov;
            farHalfH = camera.FarPlane * tanHalfFov;
        }
        const float nearHalfW = nearHalfH * aspectRatio;
        const float farHalfW = farHalfH * aspectRatio;

        const Math::Vector3 nearCorners[4] = {
            {-nearHalfW, -nearHalfH, nearZ},
            { nearHalfW, -nearHalfH, nearZ},
            { nearHalfW,  nearHalfH, nearZ},
            {-nearHalfW,  nearHalfH, nearZ}
        };
        const Math::Vector3 farCorners[4] = {
            {-farHalfW, -farHalfH, farZ},
            { farHalfW, -farHalfH, farZ},
            { farHalfW,  farHalfH, farZ},
            {-farHalfW,  farHalfH, farZ}
        };

        const RenderColor nearColor = camera.Primary ? PrimaryNearPlaneColor : NearPlaneColor;
        const RenderColor arrowColor = camera.Primary ? PrimaryForwardArrowColor : ForwardArrowColor;

        // Near and far clipping plane rectangles.
        AddRect(lines, basis, nearCorners, nearColor);
        AddRect(lines, basis, farCorners, FarPlaneColor);

        // Side edges from near plane to far plane, and apex rays from camera origin to near plane.
        for (int i = 0; i < 4; ++i)
        {
            AddLine(lines, basis, nearCorners[i], farCorners[i], FrustumEdgeColor);
            if (!camera.Orthographic)
                AddLine(lines, basis, {0.0f, 0.0f, 0.0f}, nearCorners[i], nearColor);
        }

        // Forward direction arrow extending through the frustum center along -Z.
        const float arrowTipZ = -std::min(camera.FarPlane, std::max(camera.NearPlane + 1.5f, 2.5f));
        const float headBackZ = arrowTipZ + std::min(0.25f, (camera.FarPlane - camera.NearPlane) * 0.25f);
        AddLine(lines, basis, {0.0f, 0.0f, nearZ}, {0.0f, 0.0f, arrowTipZ}, arrowColor);
        AddLine(lines, basis, {0.0f, 0.0f, arrowTipZ}, {-0.10f, 0.0f, headBackZ}, arrowColor);
        AddLine(lines, basis, {0.0f, 0.0f, arrowTipZ}, { 0.10f, 0.0f, headBackZ}, arrowColor);
        AddLine(lines, basis, {0.0f, 0.0f, arrowTipZ}, {0.0f,  0.10f, headBackZ}, arrowColor);
        AddLine(lines, basis, {0.0f, 0.0f, arrowTipZ}, {0.0f, -0.10f, headBackZ}, arrowColor);

        return lines;
    }

    std::vector<CameraDebugLine> BuildSceneCameraDebugLines(
        const Scene& scene, const std::vector<Entity>& selections, float aspectRatio)
    {
        std::vector<CameraDebugLine> lines;
        const auto& registry = scene.GetRegistry();
        for (const Entity entity : scene.GetEntities())
        {
            if (!registry.Has<CameraComponent>(entity) || !registry.Has<Transform>(entity))
                continue;
            Math::Matrix4 world;
            try
            {
                world = scene.GetWorldTransform(entity);
            }
            catch (const std::exception&)
            {
                continue;
            }
            const CameraComponent& camera = registry.Get<CameraComponent>(entity);
            const bool selected = IsSelected(entity, selections);
            const auto iconLines = BuildCameraIconLines(camera, world, selected);
            lines.insert(lines.end(), iconLines.begin(), iconLines.end());
            if (selected)
            {
                const auto frustumLines = BuildCameraFrustumLines(camera, world, aspectRatio);
                lines.insert(lines.end(), frustumLines.begin(), frustumLines.end());
            }
        }
        return lines;
    }
}
