#include "Input.h"

#include <Core/Events/EventDispatcher.h>

namespace Artnae
{
    void Input::ProcessEvent(Event& event)
    {
        EventDispatcher dispatcher(event);
        dispatcher.Dispatch<KeyPressedEvent>([this](KeyPressedEvent& keyEvent) {
            if (keyEvent.GetKeyCode() != KeyCode::Unknown)
                m_PressedKeys.insert(keyEvent.GetKeyCode());
            return false;
        });
        dispatcher.Dispatch<KeyReleasedEvent>([this](KeyReleasedEvent& keyEvent) {
            m_PressedKeys.erase(keyEvent.GetKeyCode());
            return false;
        });
        dispatcher.Dispatch<MouseMovedEvent>([this](MouseMovedEvent& mouseEvent) {
            m_MouseX = mouseEvent.GetX();
            m_MouseY = mouseEvent.GetY();
            return false;
        });
        dispatcher.Dispatch<MouseButtonPressedEvent>([this](MouseButtonPressedEvent& mouseEvent) {
            if (mouseEvent.GetButton() != MouseButton::Unknown)
                m_PressedMouseButtons.insert(mouseEvent.GetButton());
            m_MouseX = mouseEvent.GetX();
            m_MouseY = mouseEvent.GetY();
            return false;
        });
        dispatcher.Dispatch<MouseButtonReleasedEvent>([this](MouseButtonReleasedEvent& mouseEvent) {
            m_PressedMouseButtons.erase(mouseEvent.GetButton());
            m_MouseX = mouseEvent.GetX();
            m_MouseY = mouseEvent.GetY();
            return false;
        });
    }

    bool Input::IsKeyDown(KeyCode keyCode) const noexcept
    {
        return m_PressedKeys.contains(keyCode);
    }

    bool Input::IsMouseButtonDown(MouseButton button) const noexcept
    {
        return m_PressedMouseButtons.contains(button);
    }
}
