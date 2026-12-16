#pragma once

#include <Core/Events/Event.h>

#include <cstdint>
#include <unordered_set>

namespace Artnae
{
    class Input
    {
    public:
        void BeginFrame();
        void ProcessEvent(Event& event);

        [[nodiscard]] bool IsKeyDown(KeyCode keyCode) const noexcept;
        [[nodiscard]] bool WasKeyPressedThisFrame(KeyCode keyCode) const noexcept;
        [[nodiscard]] bool WasKeyReleasedThisFrame(KeyCode keyCode) const noexcept;
        [[nodiscard]] bool IsMouseButtonDown(MouseButton button) const noexcept;
        [[nodiscard]] bool WasMouseButtonPressedThisFrame(MouseButton button) const noexcept;
        [[nodiscard]] bool WasMouseButtonReleasedThisFrame(MouseButton button) const noexcept;
        [[nodiscard]] float GetMouseX() const noexcept { return m_MouseX; }
        [[nodiscard]] float GetMouseY() const noexcept { return m_MouseY; }

    private:
        std::unordered_set<KeyCode> m_PressedKeys;
        std::unordered_set<KeyCode> m_KeysPressedThisFrame;
        std::unordered_set<KeyCode> m_KeysReleasedThisFrame;
        std::unordered_set<MouseButton> m_PressedMouseButtons;
        std::unordered_set<MouseButton> m_MouseButtonsPressedThisFrame;
        std::unordered_set<MouseButton> m_MouseButtonsReleasedThisFrame;
        float m_MouseX = 0.0f;
        float m_MouseY = 0.0f;
    };
}
