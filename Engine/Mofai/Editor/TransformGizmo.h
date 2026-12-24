#pragma once

#include "EditorCamera.h"
#include "TransformMath.h"

#include <cstdint>
#include <vector>

namespace Mofai::Editor
{
    enum class GizmoTool : std::uint8_t { Translate, Rotate, Scale };
    enum class GizmoSpace : std::uint8_t { World, Local };
    enum class GizmoHandle : std::uint8_t { None, X, Y, Z, Center };

    struct GizmoFrame
    {
        Math::Vector3 Pivot{0.0f};
        Math::Quaternion Orientation{1.0f, 0.0f, 0.0f, 0.0f};
        float Size = 1.0f;
    };

    struct TransformSnapSettings
    {
        bool Enabled = false;
        float TranslationStep = 1.0f;
        float RotationStepDegrees = 15.0f;
        float ScaleStep = 0.25f;
    };

    struct GizmoDrag
    {
        TransformMath::Snapshot Snapshot;
        // Multi-selection drags retain one snapshot per selected entity.
        std::vector<TransformMath::Snapshot> Snapshots;
        GizmoFrame Frame;
        GizmoTool Tool = GizmoTool::Translate;
        GizmoSpace Space = GizmoSpace::World;
        GizmoHandle Handle = GizmoHandle::None;
        Math::Vector2 StartPointer{0.0f};
        Math::Vector3 StartDirection{0.0f};
        float StartAxis = 0.0f;
        float PreviousAngle = 0.0f;
        float TotalAngle = 0.0f;
        TransformSnapSettings Snap;
    };

    namespace TransformGizmo
    {
        constexpr float HandlePixels = 80.0f;
        constexpr float MinimumScaleFactor = 0.001f;
        constexpr float MaximumScaleFactor = 1000.0f;

        [[nodiscard]] Math::Vector3 Axis(GizmoHandle handle) noexcept;
        [[nodiscard]] bool MakeFrame(
            const Scene& scene, Entity entity, const EditorCamera& camera, GizmoSpace space,
            GizmoFrame& frame);
        // Multi-selection frames pivot at the average world position; local orientation uses the first entity.
        [[nodiscard]] bool MakeFrame(
            const Scene& scene, const std::vector<Entity>& entities, const EditorCamera& camera,
            GizmoSpace space, GizmoFrame& frame);
        [[nodiscard]] GizmoHandle HitTest(
            const GizmoFrame& frame, GizmoTool tool, const EditorCamera& camera,
            const Math::Vector2& pointer, float tolerance = 7.0f) noexcept;
        [[nodiscard]] bool BeginDrag(
            const Scene& scene, Entity entity, const GizmoFrame& frame, GizmoTool tool,
            GizmoSpace space, GizmoHandle handle, const EditorCamera& camera,
            const Math::Vector2& pointer, GizmoDrag& drag);
        [[nodiscard]] bool BeginDrag(
            const Scene& scene, const std::vector<Entity>& entities, const GizmoFrame& frame,
            GizmoTool tool, GizmoSpace space, GizmoHandle handle, const EditorCamera& camera,
            const Math::Vector2& pointer, GizmoDrag& drag);
        // Updates only the drag's angle tracking and the output. The scene is written by the controller.
        [[nodiscard]] bool EvaluateDrag(
            GizmoDrag& drag, const EditorCamera& camera, const Math::Vector2& pointer,
            Transform& result) noexcept;
        // Evaluates the shared transform delta for every snapshot in a single- or multi-selection drag.
        [[nodiscard]] bool EvaluateDrag(
            GizmoDrag& drag, const EditorCamera& camera, const Math::Vector2& pointer,
            std::vector<Transform>& results) noexcept;
    }
}
