#include "TransformGizmo.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Artnae::Editor::TransformGizmo
{
    namespace
    {
        constexpr float Pi = 3.14159265358979323846f;
        constexpr float Epsilon = 1e-5f;

        bool Finite(const Math::Vector2& p) noexcept
        {
            return std::isfinite(p.x) && std::isfinite(p.y);
        }

        Math::Vector3 WorldAxis(const GizmoFrame& frame, GizmoHandle handle) noexcept
        {
            return frame.Orientation * Axis(handle);
        }

        float SegmentDistance(const Math::Vector2& p, const Math::Vector2& a, const Math::Vector2& b) noexcept
        {
            const auto segment = b - a;
            const float length = glm::dot(segment, segment);
            const float t = length > Epsilon ? std::clamp(glm::dot(p - a, segment) / length, 0.0f, 1.0f) : 0.0f;
            return glm::length(p - (a + t * segment));
        }

        bool AxisParameter(const CameraRay& ray, const Math::Vector3& pivot, const Math::Vector3& axis, float& value)
        {
            const float alignment = glm::dot(ray.Direction, axis);
            const float denominator = 1.0f - alignment * alignment;
            if (denominator < Epsilon)
                return false;
            const auto offset = ray.Origin - pivot;
            value = (glm::dot(offset, axis) - glm::dot(offset, ray.Direction) * alignment) / denominator;
            return std::isfinite(value);
        }

        bool PlaneDirection(
            const CameraRay& ray, const Math::Vector3& pivot, const Math::Vector3& axis, Math::Vector3& direction)
        {
            const float denominator = glm::dot(ray.Direction, axis);
            if (std::abs(denominator) < Epsilon)
                return false;
            const float distance = glm::dot(pivot - ray.Origin, axis) / denominator;
            if (distance <= 0.0f || !std::isfinite(distance))
                return false;
            const auto offset = ray.Origin + ray.Direction * distance - pivot;
            const float length = glm::length(offset);
            if (!std::isfinite(length) || length < Epsilon)
                return false;
            direction = offset / length;
            return true;
        }

        constexpr GizmoHandle Axes[]{GizmoHandle::X, GizmoHandle::Y, GizmoHandle::Z};
    }

    Math::Vector3 Axis(GizmoHandle handle) noexcept
    {
        switch (handle)
        {
            case GizmoHandle::X: return {1, 0, 0};
            case GizmoHandle::Y: return {0, 1, 0};
            case GizmoHandle::Z: return {0, 0, 1};
            default: return {0, 0, 0};
        }
    }

    bool MakeFrame(const Scene& scene, Entity entity, const EditorCamera& camera, GizmoSpace space, GizmoFrame& frame)
    {
        Math::Matrix4 world;
        if (!TransformMath::GetWorldMatrix(scene, entity, world))
            return false;
        GizmoFrame candidate;
        candidate.Pivot = Math::Vector3{world[3]};
        if (space == GizmoSpace::Local)
        {
            Transform transform;
            if (!TransformMath::Decompose(world, transform))
                return false;
            candidate.Orientation = transform.Rotation;
        }
        const auto viewPosition = camera.GetViewMatrix() * Math::Vector4{candidate.Pivot, 1.0f};
        const float height = camera.GetViewportHeight();
        const float projectionScale = camera.GetProjectionMatrix()[1][1];
        const float depth = camera.GetProjectionType() == ProjectionType::Perspective ? -viewPosition.z : 1.0f;
        if (height <= 0.0f || projectionScale <= 0.0f || depth <= 0.0f)
            return false;
        candidate.Size = 2.0f * depth * HandlePixels / (projectionScale * height);
        if (!std::isfinite(candidate.Size) || candidate.Size <= Epsilon)
            return false;
        frame = candidate;
        return true;
    }

    GizmoHandle HitTest(
        const GizmoFrame& frame, GizmoTool tool, const EditorCamera& camera,
        const Math::Vector2& pointer, float tolerance) noexcept
    {
        if (!Finite(pointer) || !std::isfinite(tolerance) || tolerance < 0.0f)
            return GizmoHandle::None;
        Math::Vector2 center;
        if (!camera.WorldToScreen(frame.Pivot, center))
            return GizmoHandle::None;
        if (tool == GizmoTool::Scale && glm::length(pointer - center) <= tolerance + 3.0f)
            return GizmoHandle::Center;

        GizmoHandle best = GizmoHandle::None;
        float bestDistance = tolerance;
        for (const auto handle : Axes)
        {
            const auto axis = WorldAxis(frame, handle);
            float distance = std::numeric_limits<float>::infinity();
            if (tool == GizmoTool::Rotate)
            {
                const auto u = WorldAxis(frame, handle == GizmoHandle::X ? GizmoHandle::Y : GizmoHandle::X);
                const auto v = glm::cross(axis, u);
                Math::Vector2 previous;
                bool valid = camera.WorldToScreen(frame.Pivot + u * frame.Size, previous);
                for (int i = 1; i <= 64; ++i)
                {
                    const float angle = 2.0f * Pi * static_cast<float>(i) / 64.0f;
                    Math::Vector2 next;
                    const bool nextValid = camera.WorldToScreen(
                        frame.Pivot + frame.Size * (u * std::cos(angle) + v * std::sin(angle)), next);
                    if (valid && nextValid)
                        distance = std::min(distance, SegmentDistance(pointer, previous, next));
                    previous = next;
                    valid = nextValid;
                }
            }
            else
            {
                Math::Vector2 start, end;
                if (camera.WorldToScreen(frame.Pivot + axis * frame.Size * 0.24f, start) &&
                    camera.WorldToScreen(frame.Pivot + axis * frame.Size, end))
                    distance = SegmentDistance(pointer, start, end);
            }
            if (distance <= bestDistance && (best == GizmoHandle::None || distance < bestDistance))
            {
                best = handle;
                bestDistance = distance;
            }
        }
        return best;
    }

    bool BeginDrag(
        const Scene& scene, Entity entity, const GizmoFrame& frame, GizmoTool tool,
        GizmoSpace space, GizmoHandle handle, const EditorCamera& camera,
        const Math::Vector2& pointer, GizmoDrag& drag)
    {
        if (!Finite(pointer) || handle == GizmoHandle::None ||
            (handle == GizmoHandle::Center && tool != GizmoTool::Scale))
            return false;
        GizmoDrag candidate;
        if (!TransformMath::Capture(scene, entity, candidate.Snapshot))
            return false;
        candidate.Frame = frame;
        candidate.Tool = tool;
        candidate.Space = space;
        candidate.Handle = handle;
        candidate.StartPointer = pointer;
        const auto ray = camera.ScreenPointToRay(pointer.x, pointer.y);
        const auto axis = WorldAxis(frame, handle);
        if (tool == GizmoTool::Translate && !AxisParameter(ray, frame.Pivot, axis, candidate.StartAxis))
            return false;
        if (tool == GizmoTool::Rotate && !PlaneDirection(ray, frame.Pivot, axis, candidate.StartDirection))
            return false;
        if (tool == GizmoTool::Scale && handle != GizmoHandle::Center)
        {
            Math::Vector2 a, b;
            if (!camera.WorldToScreen(frame.Pivot, a) || !camera.WorldToScreen(frame.Pivot + axis * frame.Size, b) ||
                glm::length(b - a) < 5.0f)
                return false;
        }
        drag = candidate;
        return true;
    }

    bool EvaluateDrag(
        GizmoDrag& drag, const EditorCamera& camera, const Math::Vector2& pointer, Transform& result) noexcept
    {
        if (!Finite(pointer))
            return false;
        const auto axis = WorldAxis(drag.Frame, drag.Handle);
        const auto ray = camera.ScreenPointToRay(pointer.x, pointer.y);
        if (drag.Tool == GizmoTool::Translate)
        {
            float current;
            return AxisParameter(ray, drag.Frame.Pivot, axis, current) &&
                TransformMath::SetWorldPosition(drag.Snapshot,
                    drag.Frame.Pivot + axis * (current - drag.StartAxis), result);
        }
        if (drag.Tool == GizmoTool::Rotate)
        {
            Math::Vector3 current;
            if (!PlaneDirection(ray, drag.Frame.Pivot, axis, current))
                return false;
            const float angle = std::atan2(glm::dot(axis, glm::cross(drag.StartDirection, current)),
                glm::dot(drag.StartDirection, current));
            float step = angle - drag.PreviousAngle;
            if (step > Pi) step -= 2.0f * Pi;
            if (step < -Pi) step += 2.0f * Pi;
            drag.TotalAngle += step;
            drag.PreviousAngle = angle;
            const auto delta = glm::angleAxis(drag.TotalAngle,
                drag.Space == GizmoSpace::Local ? Axis(drag.Handle) : axis);
            return drag.Space == GizmoSpace::Local
                ? TransformMath::RotateLocal(drag.Snapshot.InitialLocal, delta, result)
                : TransformMath::RotateWorld(drag.Snapshot, delta, drag.Frame.Pivot, result);
        }
        Math::Vector2 center, end;
        if (!camera.WorldToScreen(drag.Frame.Pivot, center))
            return false;
        float amount;
        if (drag.Handle == GizmoHandle::Center)
        {
            const auto delta = pointer - drag.StartPointer;
            amount = (delta.x - delta.y) / HandlePixels;
        }
        else
        {
            if (!camera.WorldToScreen(drag.Frame.Pivot + axis * drag.Frame.Size, end))
                return false;
            const auto direction = end - center;
            const float length = glm::length(direction);
            if (length < Epsilon)
                return false;
            amount = glm::dot(pointer - drag.StartPointer, direction / length) / length;
        }
        if (!std::isfinite(amount))
            return false;
        const float factor = std::clamp(1.0f + amount, MinimumScaleFactor, MaximumScaleFactor);
        Math::Vector3 factors{factor};
        if (drag.Handle != GizmoHandle::Center)
            factors = Math::Vector3{1.0f} + Axis(drag.Handle) * (factor - 1.0f);
        return drag.Space == GizmoSpace::Local
            ? TransformMath::ScaleLocal(drag.Snapshot.InitialLocal, factors, result)
            : TransformMath::ScaleWorld(drag.Snapshot, factors, drag.Frame.Pivot, result);
    }
}
