#pragma once

#include "EditorCamera.h"

#include <Math/Math.h>

#include <array>
#include <cstdint>

namespace Artnae
{
    class Entity;
    class Renderer;
    class Scene;
}

namespace Artnae::Editor
{
    enum class ViewportInteractionState : std::uint8_t
    {
        Idle = 0,
        CameraOrbit,
        CameraPan,
        CameraFly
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

        [[nodiscard]] const ViewportButtonState& GetButton(ViewportMouseButton button) const noexcept;
        [[nodiscard]] const ViewportKeyState& GetKey(ViewportNavigationKey key) const noexcept;
    };

    // Headless viewport interaction state machine. Stage 2 owns camera navigation only;
    // unpressed left clicks are intentionally reserved for later picking/gizmo stages.
    class ViewportController
    {
    public:
        ViewportController() = default;

        void Update(
            const ViewportInput& input,
            Scene* activeScene,
            Entity* selection,
            const Renderer* renderer = nullptr) noexcept;
        void CancelInteraction() noexcept;

        [[nodiscard]] ViewportInteractionState GetInteractionState() const noexcept { return m_State; }
        [[nodiscard]] bool IsInteracting() const noexcept { return m_State != ViewportInteractionState::Idle; }
        [[nodiscard]] bool IsHovered() const noexcept { return m_Hovered; }
        [[nodiscard]] bool WasEscapeConsumed() const noexcept { return m_EscapeConsumed; }
        [[nodiscard]] bool IsButtonHeld(ViewportMouseButton button) const noexcept;
        [[nodiscard]] bool IsKeyHeld(ViewportNavigationKey key) const noexcept;

        [[nodiscard]] EditorCamera& GetCamera() noexcept { return m_Camera; }
        [[nodiscard]] const EditorCamera& GetCamera() const noexcept { return m_Camera; }
        void ToggleProjectionMode() noexcept;

    private:
        void BeginGesture(ViewportInteractionState state, ViewportMouseButton button) noexcept;
        void EndGesture() noexcept;
        void UpdateHeldStates(const ViewportInput& input) noexcept;
        void ApplyActiveNavigation(const ViewportInput& input, const Math::Vector2& delta) noexcept;

        EditorCamera m_Camera;
        ViewportInteractionState m_State = ViewportInteractionState::Idle;
        ViewportMouseButton m_ActiveButton = ViewportMouseButton::Left;
        bool m_Hovered = false;
        bool m_EscapeConsumed = false;
        bool m_SuppressNextInput = false;
        std::array<bool, static_cast<std::size_t>(ViewportMouseButton::Count)> m_ButtonHeld{};
        std::array<bool, static_cast<std::size_t>(ViewportNavigationKey::Count)> m_KeyHeld{};
    };
}
