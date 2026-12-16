#include "Input.h"

#include <Core/Events/EventDispatcher.h>

namespace Artnae
{
    void Input::BeginFrame()
    {
        m_KeysPressedThisFrame.clear();
        m_KeysReleasedThisFrame.clear();
        m_MouseButtonsPressedThisFrame.clear();
        m_MouseButtonsReleasedThisFrame.clear();
        m_ScrollXDelta = 0.0f;
        m_ScrollYDelta = 0.0f;
    }

    void Input::ProcessEvent(Event& event)
    {
        EventDispatcher dispatcher(event);
        dispatcher.Dispatch<KeyPressedEvent>([this](KeyPressedEvent& keyEvent) {
            if (keyEvent.GetKeyCode() != KeyCode::Unknown)
            {
                if (m_PressedKeys.insert(keyEvent.GetKeyCode()).second && !keyEvent.IsRepeat())
                    m_KeysPressedThisFrame.insert(keyEvent.GetKeyCode());
            }
            return false;
        });
        dispatcher.Dispatch<KeyReleasedEvent>([this](KeyReleasedEvent& keyEvent) {
            if (m_PressedKeys.erase(keyEvent.GetKeyCode()) > 0)
                m_KeysReleasedThisFrame.insert(keyEvent.GetKeyCode());
            return false;
        });
        dispatcher.Dispatch<MouseMovedEvent>([this](MouseMovedEvent& mouseEvent) {
            m_MouseX = mouseEvent.GetX();
            m_MouseY = mouseEvent.GetY();
            return false;
        });
        dispatcher.Dispatch<MouseScrolledEvent>([this](MouseScrolledEvent& mouseEvent) {
            m_ScrollXDelta += mouseEvent.GetXOffset();
            m_ScrollYDelta += mouseEvent.GetYOffset();
            return false;
        });
        dispatcher.Dispatch<MouseButtonPressedEvent>([this](MouseButtonPressedEvent& mouseEvent) {
            if (mouseEvent.GetButton() != MouseButton::Unknown)
            {
                if (m_PressedMouseButtons.insert(mouseEvent.GetButton()).second)
                    m_MouseButtonsPressedThisFrame.insert(mouseEvent.GetButton());
            }
            m_MouseX = mouseEvent.GetX();
            m_MouseY = mouseEvent.GetY();
            return false;
        });
        dispatcher.Dispatch<MouseButtonReleasedEvent>([this](MouseButtonReleasedEvent& mouseEvent) {
            if (m_PressedMouseButtons.erase(mouseEvent.GetButton()) > 0)
                m_MouseButtonsReleasedThisFrame.insert(mouseEvent.GetButton());
            m_MouseX = mouseEvent.GetX();
            m_MouseY = mouseEvent.GetY();
            return false;
        });
        dispatcher.Dispatch<WindowFocusLostEvent>([this](WindowFocusLostEvent&) {
            m_KeysReleasedThisFrame.insert(m_PressedKeys.begin(), m_PressedKeys.end());
            m_MouseButtonsReleasedThisFrame.insert(
                m_PressedMouseButtons.begin(), m_PressedMouseButtons.end());
            m_PressedKeys.clear();
            m_PressedMouseButtons.clear();
            return false;
        });
    }

    bool Input::IsKeyDown(KeyCode keyCode) const noexcept
    {
        return m_PressedKeys.contains(keyCode);
    }

    bool Input::WasKeyPressedThisFrame(KeyCode keyCode) const noexcept
    {
        return m_KeysPressedThisFrame.contains(keyCode);
    }

    bool Input::WasKeyReleasedThisFrame(KeyCode keyCode) const noexcept
    {
        return m_KeysReleasedThisFrame.contains(keyCode);
    }

    bool Input::IsMouseButtonDown(MouseButton button) const noexcept
    {
        return m_PressedMouseButtons.contains(button);
    }

    bool Input::WasMouseButtonPressedThisFrame(MouseButton button) const noexcept
    {
        return m_MouseButtonsPressedThisFrame.contains(button);
    }

    bool Input::WasMouseButtonReleasedThisFrame(MouseButton button) const noexcept
    {
        return m_MouseButtonsReleasedThisFrame.contains(button);
    }
}
