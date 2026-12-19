#include "ViewportController.h"
#include "ViewportPicking.h"

#include <algorithm>
#include <cmath>

namespace Artnae::Editor
{
    namespace
    {
        constexpr float OrbitSensitivity = 0.005f;
        constexpr float FlyLookSensitivity = 0.0035f;

        bool IndexInRange(std::size_t index, std::size_t count) noexcept
        {
            return index < count;
        }
    }

    const ViewportButtonState& ViewportInput::GetButton(ViewportMouseButton button) const noexcept
    {
        static constexpr ViewportButtonState Empty;
        switch (button)
        {
            case ViewportMouseButton::Left: return Left;
            case ViewportMouseButton::Middle: return Middle;
            case ViewportMouseButton::Right: return Right;
            default: return Empty;
        }
    }

    const ViewportKeyState& ViewportInput::GetKey(ViewportNavigationKey key) const noexcept
    {
        static constexpr ViewportKeyState Empty;
        switch (key)
        {
            case ViewportNavigationKey::Forward: return MoveForward;
            case ViewportNavigationKey::Backward: return MoveBackward;
            case ViewportNavigationKey::Left: return MoveLeft;
            case ViewportNavigationKey::Right: return MoveRight;
            case ViewportNavigationKey::Up: return MoveUp;
            case ViewportNavigationKey::Down: return MoveDown;
            case ViewportNavigationKey::Boost: return Boost;
            default: return Empty;
        }
    }

    bool ViewportController::IsButtonHeld(ViewportMouseButton button) const noexcept
    {
        const auto index = static_cast<std::size_t>(button);
        return IndexInRange(index, m_ButtonHeld.size()) && m_ButtonHeld[index];
    }

    bool ViewportController::IsKeyHeld(ViewportNavigationKey key) const noexcept
    {
        const auto index = static_cast<std::size_t>(key);
        return IndexInRange(index, m_KeyHeld.size()) && m_KeyHeld[index];
    }

    void ViewportController::ToggleProjectionMode() noexcept
    {
        m_Camera.ToggleProjectionMode();
    }

    bool ViewportController::IsGizmoDragging() const noexcept
    {
        return m_State == ViewportInteractionState::GizmoDragTranslate ||
            m_State == ViewportInteractionState::GizmoDragRotate ||
            m_State == ViewportInteractionState::GizmoDragScale;
    }

    void ViewportController::CancelGizmo() noexcept
    {
        if (m_GizmoScene)
            (void)TransformMath::Restore(*m_GizmoScene, m_GizmoDrag.Snapshot);
        m_GizmoScene = nullptr;
        m_ActiveHandle = GizmoHandle::None;
        m_HoveredHandle = GizmoHandle::None;
    }

    void ViewportController::SetGizmoTool(GizmoTool tool) noexcept
    {
        if (m_GizmoTool != tool)
        {
            CancelInteraction();
            m_GizmoTool = tool;
        }
    }

    void ViewportController::SetGizmoSpace(GizmoSpace space) noexcept
    {
        if (m_GizmoSpace != space)
        {
            CancelInteraction();
            m_GizmoSpace = space;
        }
    }

    void ViewportController::SetClickThreshold(float pixels) noexcept
    {
        if (std::isfinite(pixels) && pixels >= 0.0f)
            m_ClickThreshold = pixels;
    }

    void ViewportController::BeginGesture(
        ViewportInteractionState state,
        ViewportMouseButton button) noexcept
    {
        m_PickPending = false;
        m_PickScene = nullptr;
        m_State = state;
        m_ActiveButton = button;
    }

    void ViewportController::EndGesture() noexcept
    {
        m_State = ViewportInteractionState::Idle;
    }

    void ViewportController::UpdateHeldStates(const ViewportInput& input) noexcept
    {
        for (std::size_t index = 0; index < m_ButtonHeld.size(); ++index)
        {
            const auto button = static_cast<ViewportMouseButton>(index);
            m_ButtonHeld[index] = input.GetButton(button).Down;
        }
        for (std::size_t index = 0; index < m_KeyHeld.size(); ++index)
        {
            const auto key = static_cast<ViewportNavigationKey>(index);
            m_KeyHeld[index] = input.GetKey(key).Down;
        }
    }

    void ViewportController::CancelInteraction() noexcept
    {
        CancelGizmo();
        m_State = ViewportInteractionState::Idle;
        m_Hovered = false;
        m_EscapeConsumed = false;
        m_PickPending = false;
        m_PickScene = nullptr;
        m_ButtonHeld.fill(false);
        m_KeyHeld.fill(false);
        m_SuppressNextInput = true;
    }

    void ViewportController::ApplyActiveNavigation(
        const ViewportInput& input,
        const Math::Vector2& delta) noexcept
    {
        switch (m_State)
        {
            case ViewportInteractionState::CameraOrbit:
                m_Camera.Orbit(
                    -delta.x * OrbitSensitivity,
                    -delta.y * OrbitSensitivity);
                break;
            case ViewportInteractionState::CameraPan:
                m_Camera.Pan(
                    delta.x,
                    delta.y,
                    input.ViewportWidth,
                    input.ViewportHeight);
                break;
            case ViewportInteractionState::CameraFly:
            {
                m_Camera.FlyLook(
                    -delta.x * FlyLookSensitivity,
                    -delta.y * FlyLookSensitivity);
                const float forward =
                    (IsKeyHeld(ViewportNavigationKey::Forward) ? 1.0f : 0.0f) -
                    (IsKeyHeld(ViewportNavigationKey::Backward) ? 1.0f : 0.0f);
                const float right =
                    (IsKeyHeld(ViewportNavigationKey::Right) ? 1.0f : 0.0f) -
                    (IsKeyHeld(ViewportNavigationKey::Left) ? 1.0f : 0.0f);
                const float up =
                    (IsKeyHeld(ViewportNavigationKey::Up) ? 1.0f : 0.0f) -
                    (IsKeyHeld(ViewportNavigationKey::Down) ? 1.0f : 0.0f);
                m_Camera.FlyMove(
                    forward,
                    right,
                    up,
                    input.DeltaSeconds,
                    IsKeyHeld(ViewportNavigationKey::Boost));
                break;
            }
            default:
                break;
        }
    }

    void ViewportController::Update(
        const ViewportInput& input,
        Scene* activeScene,
        Entity* selection,
        const Renderer* renderer)
    {
        m_EscapeConsumed = false;

        const bool validViewportSize = std::isfinite(input.ViewportWidth) &&
            std::isfinite(input.ViewportHeight) &&
            input.ViewportWidth > 0.0f && input.ViewportHeight > 0.0f;
        if (input.Valid && validViewportSize)
        {
            m_Camera.SetViewportSize(input.ViewportWidth, input.ViewportHeight);
        }

        const bool blocked = !input.WindowFocused ||
            input.FocusLost ||
            input.TextInputOwned ||
            input.PopupOpen ||
            input.OtherItemActive;
        const bool usable = input.Valid && validViewportSize && !blocked;
        if (!usable)
        {
            CancelInteraction();
            return;
        }

        UpdateHeldStates(input);
        m_Hovered = input.Hovered;

        const bool suppress = m_SuppressNextInput;
        m_SuppressNextInput = false;
        const float wheel = suppress ? 0.0f : input.WheelDelta;
        const Math::Vector2 delta = suppress ? Math::Vector2{0.0f} : input.PointerDelta;

        if (IsInteracting())
        {
            if (IsGizmoDragging() &&
                (activeScene != m_GizmoScene || !selection || *selection != m_GizmoDrag.Snapshot.EntityId ||
                    !activeScene || !activeScene->GetRegistry().IsAlive(*selection) ||
                    activeScene->GetParent(*selection) != m_GizmoDrag.Snapshot.Parent))
            {
                CancelInteraction();
                return;
            }
            if (input.Escape.Pressed)
            {
                CancelInteraction();
                m_EscapeConsumed = true;
                return;
            }

            const ViewportButtonState& activeButton = input.GetButton(m_ActiveButton);
            if (IsGizmoDragging())
            {
                if (std::isfinite(input.PointerPosition.x) && std::isfinite(input.PointerPosition.y))
                {
                    Transform result;
                    if (TransformGizmo::EvaluateDrag(m_GizmoDrag, m_Camera, input.PointerPosition, result))
                        activeScene->GetRegistry().Get<Transform>(*selection) = result;
                }
                if (!activeButton.Down || activeButton.Released)
                {
                    m_GizmoScene = nullptr; // Commit the last valid transform.
                    m_ActiveHandle = GizmoHandle::None;
                    m_HoveredHandle = GizmoHandle::None;
                    EndGesture();
                }
                return;
            }
            if (!activeButton.Down || activeButton.Released)
            {
                EndGesture();
                return;
            }

            ApplyActiveNavigation(input, delta);
            return;
        }

        const auto insideImage = [&input]() {
            const auto& p = input.PointerPosition;
            return input.Hovered && std::isfinite(p.x) && std::isfinite(p.y) &&
                p.x >= 0.0f && p.y >= 0.0f && p.x < input.ViewportWidth && p.y < input.ViewportHeight;
        };
        const auto completePick = [&]() {
            if (renderer && renderer->IsReady())
            {
                const auto ray = m_Camera.ScreenPointToRay(input.PointerPosition.x, input.PointerPosition.y);
                const auto candidates = BuildViewportPickCandidates(*activeScene, *renderer);
                *selection = PickViewport(ray, candidates).EntityId;
            }
            m_PickPending = false;
            m_PickScene = nullptr;
        };

        m_HoveredHandle = GizmoHandle::None;
        GizmoFrame gizmoFrame;
        const bool hasGizmo = activeScene && selection && *selection &&
            TransformGizmo::MakeFrame(*activeScene, *selection, m_Camera, m_GizmoSpace, gizmoFrame);
        if (hasGizmo && input.Hovered && !input.AltDown)
            m_HoveredHandle = TransformGizmo::HitTest(gizmoFrame, m_GizmoTool, m_Camera, input.PointerPosition);

        if (m_PickPending)
        {
            if (input.Escape.Pressed)
            {
                CancelInteraction();
                m_EscapeConsumed = true;
                return;
            }
            const bool cancelled = activeScene != m_PickScene || !selection ||
                input.Right.Pressed || input.Middle.Pressed || input.AltDown ||
                !insideImage() || glm::length(input.PointerPosition - m_PickStart) >= m_ClickThreshold;
            if (cancelled)
            {
                m_PickPending = false;
                m_PickScene = nullptr;
            }
            else if (input.Left.Released)
            {
                completePick();
            }
            else if (!input.Left.Down)
            {
                m_PickPending = false;
                m_PickScene = nullptr;
            }
        }

        if (!input.Hovered)
        {
            if (!input.WindowFocused)
                return;
        }

        if (!m_PickPending && input.Left.Pressed && !input.AltDown &&
            !input.Right.Pressed && !input.Middle.Pressed && m_HoveredHandle != GizmoHandle::None && hasGizmo &&
            TransformGizmo::BeginDrag(*activeScene, *selection, gizmoFrame, m_GizmoTool, m_GizmoSpace,
                m_HoveredHandle, m_Camera, input.PointerPosition, m_GizmoDrag))
        {
            m_GizmoScene = activeScene;
            m_ActiveHandle = m_HoveredHandle;
            const auto state = m_GizmoTool == GizmoTool::Translate ? ViewportInteractionState::GizmoDragTranslate :
                m_GizmoTool == GizmoTool::Rotate ? ViewportInteractionState::GizmoDragRotate :
                ViewportInteractionState::GizmoDragScale;
            BeginGesture(state, ViewportMouseButton::Left);
            return;
        }

        if (input.Hovered && wheel != 0.0f)
            m_Camera.Zoom(wheel);

        if (input.Hovered && input.Right.Pressed)
        {
            BeginGesture(ViewportInteractionState::CameraFly, ViewportMouseButton::Right);
            ApplyActiveNavigation(input, delta);
            return;
        }
        if (input.Hovered && input.Left.Pressed && input.AltDown)
        {
            BeginGesture(ViewportInteractionState::CameraOrbit, ViewportMouseButton::Left);
            ApplyActiveNavigation(input, delta);
            return;
        }
        if (input.Hovered && input.Middle.Pressed)
        {
            BeginGesture(ViewportInteractionState::CameraPan, ViewportMouseButton::Middle);
            ApplyActiveNavigation(input, delta);
            return;
        }
        if (!m_PickPending && input.Left.Pressed && !input.AltDown &&
            activeScene && selection && insideImage())
        {
            m_PickPending = true;
            m_PickStart = input.PointerPosition;
            m_PickScene = activeScene;
            if (input.Left.Released)
                completePick();
        }
        if (!m_PickPending)
        {
            if (input.TranslateToolPressed) SetGizmoTool(GizmoTool::Translate);
            else if (input.RotateToolPressed) SetGizmoTool(GizmoTool::Rotate);
            else if (input.ScaleToolPressed) SetGizmoTool(GizmoTool::Scale);
            if (input.ToggleSpacePressed)
                SetGizmoSpace(m_GizmoSpace == GizmoSpace::World ? GizmoSpace::Local : GizmoSpace::World);
        }
    }
}
