#include "ViewportController.h"
#include "ViewportPicking.h"

#include <algorithm>
#include <cmath>

namespace Mofai::Editor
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
        {
            if (!m_GizmoDrag.Snapshots.empty())
            {
                for (const TransformMath::Snapshot& snapshot : m_GizmoDrag.Snapshots)
                    (void)TransformMath::Restore(*m_GizmoScene, snapshot);
            }
            else if (m_GizmoDrag.Snapshot.EntityId)
                (void)TransformMath::Restore(*m_GizmoScene, m_GizmoDrag.Snapshot);
        }
        m_GizmoScene = nullptr;
        m_GizmoEntities.clear();
        m_GizmoCommitPending = false;
        m_ActiveHandle = GizmoHandle::None;
        m_HoveredHandle = GizmoHandle::None;
    }

    void ViewportController::SetSnapEnabled(bool enabled) noexcept
    {
        m_SnapSettings.Enabled = enabled;
    }

    void ViewportController::SetSnapSettings(const TransformSnapSettings& settings) noexcept
    {
        m_SnapSettings = settings;
        if (!std::isfinite(m_SnapSettings.TranslationStep) || m_SnapSettings.TranslationStep <= 0.0f)
            m_SnapSettings.TranslationStep = 1.0f;
        if (!std::isfinite(m_SnapSettings.RotationStepDegrees) || m_SnapSettings.RotationStepDegrees <= 0.0f)
            m_SnapSettings.RotationStepDegrees = 15.0f;
        if (!std::isfinite(m_SnapSettings.ScaleStep) || m_SnapSettings.ScaleStep <= 0.0f)
            m_SnapSettings.ScaleStep = 0.25f;
    }

    bool ViewportController::ConsumeGizmoCommit() noexcept
    {
        const bool committed = m_GizmoCommitPending;
        m_GizmoCommitPending = false;
        return committed;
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
        UpdateImpl(input, activeScene, nullptr, selection, renderer);
    }

    void ViewportController::Update(
        const ViewportInput& input,
        Scene* activeScene,
        std::vector<Entity>* selectionSet,
        Entity* primarySelection,
        const Renderer* renderer)
    {
        UpdateImpl(input, activeScene, selectionSet, primarySelection, renderer);
    }

    void ViewportController::UpdateImpl(
        const ViewportInput& input,
        Scene* activeScene,
        std::vector<Entity>* selectionSet,
        Entity* primarySelection,
        const Renderer* renderer)
    {
        m_EscapeConsumed = false;
        const auto collectSelection = [&]() {
            std::vector<Entity> selected;
            if (selectionSet && !selectionSet->empty())
                selected = *selectionSet;
            else if (primarySelection && *primarySelection)
                selected.push_back(*primarySelection);
            return selected;
        };
        const auto assignSingle = [&](Entity entity) {
            if (selectionSet)
            {
                selectionSet->clear();
                if (entity)
                    selectionSet->push_back(entity);
            }
            if (primarySelection)
                *primarySelection = entity;
        };
        const auto applyPick = [&](Entity picked) {
            if (!input.AdditiveSelection || !picked || !selectionSet)
            {
                assignSingle(picked);
                return;
            }
            auto found = std::find(selectionSet->begin(), selectionSet->end(), picked);
            if (found != selectionSet->end())
            {
                selectionSet->erase(found);
                if (primarySelection && *primarySelection == picked)
                    *primarySelection = selectionSet->empty() ? Entity{} : selectionSet->front();
            }
            else
            {
                selectionSet->push_back(picked);
                if (primarySelection)
                    *primarySelection = picked;
            }
        };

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
            if (IsGizmoDragging())
            {
                bool validDrag = activeScene && activeScene == m_GizmoScene && !m_GizmoEntities.empty() &&
                    collectSelection() == m_GizmoEntities;
                if (validDrag)
                {
                    for (const TransformMath::Snapshot& snapshot : m_GizmoDrag.Snapshots)
                    {
                        if (!activeScene->GetRegistry().IsAlive(snapshot.EntityId) ||
                            activeScene->GetParent(snapshot.EntityId) != snapshot.Parent)
                        {
                            validDrag = false;
                            break;
                        }
                    }
                }
                if (!validDrag)
                {
                    CancelInteraction();
                    return;
                }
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
                    std::vector<Transform> results;
                    if (TransformGizmo::EvaluateDrag(
                            m_GizmoDrag, m_Camera, input.PointerPosition, results) &&
                        results.size() == m_GizmoEntities.size())
                    {
                        for (std::size_t index = 0; index < results.size(); ++index)
                        {
                            if (activeScene->GetRegistry().IsAlive(m_GizmoEntities[index]))
                                activeScene->GetRegistry().Get<Transform>(m_GizmoEntities[index]) = results[index];
                        }
                    }
                }
                if (!activeButton.Down || activeButton.Released)
                {
                    m_GizmoCommitPending = true;
                    m_GizmoScene = nullptr; // Commit the last valid transform.
                    m_GizmoEntities.clear();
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
                applyPick(PickViewport(ray, candidates).EntityId);
            }
            m_PickPending = false;
            m_PickScene = nullptr;
        };

        m_HoveredHandle = GizmoHandle::None;
        const std::vector<Entity> selected = collectSelection();
        GizmoFrame gizmoFrame;
        const bool hasGizmo = activeScene && !selected.empty() &&
            TransformGizmo::MakeFrame(*activeScene, selected, m_Camera, m_GizmoSpace, gizmoFrame);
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
            const bool cancelled = activeScene != m_PickScene ||
                (selectionSet ? collectSelection() != selected : false) ||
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
            TransformGizmo::BeginDrag(*activeScene, selected, gizmoFrame, m_GizmoTool, m_GizmoSpace,
                m_HoveredHandle, m_Camera, input.PointerPosition, m_GizmoDrag))
        {
            m_GizmoDrag.Snap = m_SnapSettings;
            m_GizmoScene = activeScene;
            m_GizmoEntities = selected;
            m_GizmoCommitPending = false;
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
            activeScene && (selectionSet || primarySelection) && insideImage())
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
