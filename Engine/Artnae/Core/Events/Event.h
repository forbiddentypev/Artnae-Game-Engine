#pragma once

#include <cstdint>
#include <string_view>

namespace Artnae
{
    enum class EventType : std::uint8_t
    {
        None = 0,
        WindowClose,
        WindowResize,
        KeyPressed,
        KeyReleased,
        MouseMoved,
        MouseButtonPressed,
        MouseButtonReleased
    };

    enum class EventCategory : std::uint32_t
    {
        None = 0,
        Application = 1u << 0,
        Input = 1u << 1,
        Keyboard = 1u << 2,
        Mouse = 1u << 3,
        MouseButton = 1u << 4,
        Window = 1u << 5
    };

    constexpr EventCategory operator|(EventCategory left, EventCategory right) noexcept
    {
        return static_cast<EventCategory>(static_cast<std::uint32_t>(left) |
            static_cast<std::uint32_t>(right));
    }

    class Event
    {
    public:
        virtual ~Event() = default;

        [[nodiscard]] virtual EventType GetEventType() const noexcept = 0;
        [[nodiscard]] virtual std::string_view GetName() const noexcept = 0;
        [[nodiscard]] virtual EventCategory GetCategoryFlags() const noexcept = 0;

        [[nodiscard]] bool IsInCategory(EventCategory category) const noexcept;

        bool Handled = false;
    };

    class WindowCloseEvent final : public Event
    {
    public:
        [[nodiscard]] static constexpr EventType GetStaticType() noexcept { return EventType::WindowClose; }
        [[nodiscard]] EventType GetEventType() const noexcept override { return GetStaticType(); }
        [[nodiscard]] std::string_view GetName() const noexcept override { return "WindowClose"; }
        [[nodiscard]] EventCategory GetCategoryFlags() const noexcept override
        {
            return EventCategory::Application | EventCategory::Window;
        }
    };

    class WindowResizeEvent final : public Event
    {
    public:
        WindowResizeEvent(std::uint32_t width, std::uint32_t height) noexcept
            : m_Width(width), m_Height(height) {}

        [[nodiscard]] static constexpr EventType GetStaticType() noexcept { return EventType::WindowResize; }
        [[nodiscard]] EventType GetEventType() const noexcept override { return GetStaticType(); }
        [[nodiscard]] std::string_view GetName() const noexcept override { return "WindowResize"; }
        [[nodiscard]] EventCategory GetCategoryFlags() const noexcept override
        {
            return EventCategory::Application | EventCategory::Window;
        }
        [[nodiscard]] std::uint32_t GetWidth() const noexcept { return m_Width; }
        [[nodiscard]] std::uint32_t GetHeight() const noexcept { return m_Height; }

    private:
        std::uint32_t m_Width;
        std::uint32_t m_Height;
    };

    class KeyPressedEvent final : public Event
    {
    public:
        explicit KeyPressedEvent(std::int32_t keyCode, bool isRepeat = false) noexcept
            : m_KeyCode(keyCode), m_IsRepeat(isRepeat) {}

        [[nodiscard]] static constexpr EventType GetStaticType() noexcept { return EventType::KeyPressed; }
        [[nodiscard]] EventType GetEventType() const noexcept override { return GetStaticType(); }
        [[nodiscard]] std::string_view GetName() const noexcept override { return "KeyPressed"; }
        [[nodiscard]] EventCategory GetCategoryFlags() const noexcept override
        {
            return EventCategory::Input | EventCategory::Keyboard;
        }
        [[nodiscard]] std::int32_t GetKeyCode() const noexcept { return m_KeyCode; }
        [[nodiscard]] bool IsRepeat() const noexcept { return m_IsRepeat; }

    private:
        std::int32_t m_KeyCode;
        bool m_IsRepeat;
    };

    class KeyReleasedEvent final : public Event
    {
    public:
        explicit KeyReleasedEvent(std::int32_t keyCode) noexcept : m_KeyCode(keyCode) {}

        [[nodiscard]] static constexpr EventType GetStaticType() noexcept { return EventType::KeyReleased; }
        [[nodiscard]] EventType GetEventType() const noexcept override { return GetStaticType(); }
        [[nodiscard]] std::string_view GetName() const noexcept override { return "KeyReleased"; }
        [[nodiscard]] EventCategory GetCategoryFlags() const noexcept override
        {
            return EventCategory::Input | EventCategory::Keyboard;
        }
        [[nodiscard]] std::int32_t GetKeyCode() const noexcept { return m_KeyCode; }

    private:
        std::int32_t m_KeyCode;
    };

    class MouseMovedEvent final : public Event
    {
    public:
        MouseMovedEvent(float x, float y) noexcept : m_X(x), m_Y(y) {}

        [[nodiscard]] static constexpr EventType GetStaticType() noexcept { return EventType::MouseMoved; }
        [[nodiscard]] EventType GetEventType() const noexcept override { return GetStaticType(); }
        [[nodiscard]] std::string_view GetName() const noexcept override { return "MouseMoved"; }
        [[nodiscard]] EventCategory GetCategoryFlags() const noexcept override
        {
            return EventCategory::Input | EventCategory::Mouse;
        }
        [[nodiscard]] float GetX() const noexcept { return m_X; }
        [[nodiscard]] float GetY() const noexcept { return m_Y; }

    private:
        float m_X;
        float m_Y;
    };

    class MouseButtonPressedEvent final : public Event
    {
    public:
        MouseButtonPressedEvent(std::uint8_t button, float x, float y) noexcept
            : m_Button(button), m_X(x), m_Y(y) {}

        [[nodiscard]] static constexpr EventType GetStaticType() noexcept { return EventType::MouseButtonPressed; }
        [[nodiscard]] EventType GetEventType() const noexcept override { return GetStaticType(); }
        [[nodiscard]] std::string_view GetName() const noexcept override { return "MouseButtonPressed"; }
        [[nodiscard]] EventCategory GetCategoryFlags() const noexcept override
        {
            return EventCategory::Input | EventCategory::Mouse | EventCategory::MouseButton;
        }
        [[nodiscard]] std::uint8_t GetButton() const noexcept { return m_Button; }
        [[nodiscard]] float GetX() const noexcept { return m_X; }
        [[nodiscard]] float GetY() const noexcept { return m_Y; }

    private:
        std::uint8_t m_Button;
        float m_X;
        float m_Y;
    };

    class MouseButtonReleasedEvent final : public Event
    {
    public:
        MouseButtonReleasedEvent(std::uint8_t button, float x, float y) noexcept
            : m_Button(button), m_X(x), m_Y(y) {}

        [[nodiscard]] static constexpr EventType GetStaticType() noexcept { return EventType::MouseButtonReleased; }
        [[nodiscard]] EventType GetEventType() const noexcept override { return GetStaticType(); }
        [[nodiscard]] std::string_view GetName() const noexcept override { return "MouseButtonReleased"; }
        [[nodiscard]] EventCategory GetCategoryFlags() const noexcept override
        {
            return EventCategory::Input | EventCategory::Mouse | EventCategory::MouseButton;
        }
        [[nodiscard]] std::uint8_t GetButton() const noexcept { return m_Button; }
        [[nodiscard]] float GetX() const noexcept { return m_X; }
        [[nodiscard]] float GetY() const noexcept { return m_Y; }

    private:
        std::uint8_t m_Button;
        float m_X;
        float m_Y;
    };
}
