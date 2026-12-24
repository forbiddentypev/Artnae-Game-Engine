#pragma once

#include "EditorCamera.h"
#include "TransformGizmo.h"

#include <Math/Math.h>

#include <array>
#include <cstdint>
#include <vector>

namespace Mofai
{
    class Entity;
    class Renderer;
    class Scene;
}

namespace Mofai::Editor
{
    enum class ViewportInteractionState : std::uint8_t
    {
        Idle = 0,
        CameraOrbit,
        CameraPan,
        CameraFly,
        GizmoDragTranslate,
        GizmoDragRotate,
        GizmoDragScale
    };

    enum class ViewportMouseButton : std::uint8_t
    {
        Left = 0,
        Middle,
        Right,
        Count
    };

    enum class ViewportNavigationKey : std::uint8_t
    {
        Forward = 0,
        Backward,
        Left,
        Right,
        Up,
        Down,
        Boost,
        Count
    };

    struct ViewportButtonState
    {
        bool Down = false;
        bool Pressed = false;
        bool Released = false;
    };

    struct ViewportKeyState
    {
        bool Down = false;
        bool Pressed = false;
        bool Released = false;
    };

    // Engine-neutral snapshot of viewport input supplied by ViewportPanel.
    // No ImGui types appear here so controller logic stays headlessly testable.
    struct ViewportInput
    {
        bool Valid = false;
        bool Hovered = false;
        bool Active = false;
        bool WindowFocused = false;
        bool FocusLost = false;
        bool TextInputOwned = false;
        bool PopupOpen = false;
        bool OtherItemActive = false;
        bool AltDown = false;
        bool AdditiveSelection = false;

        float ViewportWidth = 0.0f;
        float ViewportHeight = 0.0f;
        int PixelWidth = 0;
        int PixelHeight = 0;
        float DeltaSeconds = 0.0f;

        Math::Vector2 PointerPosition{0.0f};
        Math::Vector2 PointerDelta{0.0f};
        float WheelDelta = 0.0f;

        ViewportButtonState Left;
        ViewportButtonState Middle;
        ViewportButtonState Right;

        ViewportKeyState MoveForward;
        ViewportKeyState MoveBackward;
        ViewportKeyState MoveLeft;
        ViewportKeyState MoveRight;
        ViewportKeyState MoveUp;
        ViewportKeyState MoveDown;
        ViewportKeyState Boost;
        ViewportKeyState Escape;
        bool TranslateToolPressed = false;
        bool RotateToolPressed = false;
        bool ScaleToolPressed = false;
        bool ToggleSpacePressed = false;

        [[nodiscard]] const ViewportButtonState& GetButton(ViewportMouseButton button) const noexcept;
        [[nodiscard]] const ViewportKeyState& GetKey(ViewportNavigationKey key) const noexcept;
    };

    // Headless viewport interaction state machine.
    class ViewportController
    {
    public:
        ViewportController() = default;

        void Update(
            const ViewportInput& input,
            Scene* activeScene,
            Entity* selection,
            const Renderer* renderer = nullptr);
        // Multi-selection overload: selectionSet and primarySelection stay synchronized.
        void Update(
            const ViewportInput& input,
            Scene* activeScene,
            std::vector<Entity>* selectionSet,
            Entity* primarySelection,
            const Renderer* renderer = nullptr);
        void CancelInteraction() noexcept;

        [[nodiscard]] ViewportInteractionState GetInteractionState() const noexcept { return m_State; }
        [[nodiscard]] bool IsInteracting() const noexcept { return m_State != ViewportInteractionState::Idle; }
        [[nodiscard]] bool IsHovered() const noexcept { return m_Hovered; }
        [[nodiscard]] bool IsPicking() const noexcept { return m_PickPending; }
        void SetClickThreshold(float pixels) noexcept;
        [[nodiscard]] bool WasEscapeConsumed() const noexcept { return m_EscapeConsumed; }
        [[nodiscard]] bool IsButtonHeld(ViewportMouseButton button) const noexcept;
        [[nodiscard]] bool IsKeyHeld(ViewportNavigationKey key) const noexcept;

        [[nodiscard]] EditorCamera& GetCamera() noexcept { return m_Camera; }
        [[nodiscard]] const EditorCamera& GetCamera() const noexcept { return m_Camera; }
        void ToggleProjectionMode() noexcept;
        void SetGizmoTool(GizmoTool tool) noexcept;
        void SetGizmoSpace(GizmoSpace space) noexcept;
        [[nodiscard]] GizmoTool GetGizmoTool() const noexcept { return m_GizmoTool; }
        [[nodiscard]] GizmoSpace GetGizmoSpace() const noexcept { return m_GizmoSpace; }
        [[nodiscard]] GizmoHandle GetHoveredHandle() const noexcept { return m_HoveredHandle; }
        [[nodiscard]] GizmoHandle GetActiveHandle() const noexcept { return m_ActiveHandle; }
        void SetSnapEnabled(bool enabled) noexcept;
        [[nodiscard]] bool IsSnapEnabled() const noexcept { return m_SnapSettings.Enabled; }
        void SetSnapSettings(const TransformSnapSettings& settings) noexcept;
        [[nodiscard]] const TransformSnapSettings& GetSnapSettings() const noexcept { return m_SnapSettings; }
        // True once after a gizmo drag releases and commits transforms.
        [[nodiscard]] bool ConsumeGizmoCommit() noexcept;

    private:
        void UpdateImpl(
            const ViewportInput& input,
            Scene* activeScene,
            std::vector<Entity>* selectionSet,
            Entity* primarySelection,
            const Renderer* renderer);
        void BeginGesture(ViewportInteractionState state, ViewportMouseButton button) noexcept;
        void EndGesture() noexcept;
        void UpdateHeldStates(const ViewportInput& input) noexcept;
        void ApplyActiveNavigation(const ViewportInput& input, const Math::Vector2& delta) noexcept;
        void CancelGizmo() noexcept;
        [[nodiscard]] bool IsGizmoDragging() const noexcept;

        EditorCamera m_Camera;
        ViewportInteractionState m_State = ViewportInteractionState::Idle;
        ViewportMouseButton m_ActiveButton = ViewportMouseButton::Left;
        bool m_Hovered = false;
        bool m_EscapeConsumed = false;
        bool m_SuppressNextInput = false;
        bool m_PickPending = false;
        float m_ClickThreshold = 4.0f;
        Math::Vector2 m_PickStart{0.0f};
        Scene* m_PickScene = nullptr;
        GizmoTool m_GizmoTool = GizmoTool::Translate;
        GizmoSpace m_GizmoSpace = GizmoSpace::World;
        GizmoHandle m_HoveredHandle = GizmoHandle::None;
        GizmoHandle m_ActiveHandle = GizmoHandle::None;
        GizmoDrag m_GizmoDrag;
        std::vector<Entity> m_GizmoEntities;
        Scene* m_GizmoScene = nullptr;
        TransformSnapSettings m_SnapSettings;
        bool m_GizmoCommitPending = false;
        std::array<bool, static_cast<std::size_t>(ViewportMouseButton::Count)> m_ButtonHeld{};
        std::array<bool, static_cast<std::size_t>(ViewportNavigationKey::Count)> m_KeyHeld{};
    };
}
