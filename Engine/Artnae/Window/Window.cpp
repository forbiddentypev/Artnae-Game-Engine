#include "Window.h"

#include <SDL3/SDL.h>

#include <limits>
#include <utility>

namespace Artnae
{
    struct Window::Impl
    {
        SDL_Window* NativeWindow = nullptr;
    };

    Window::Window() = default;

    Window::~Window()
    {
        Destroy();
    }

    Window::Window(Window&& other) noexcept = default;

    Window& Window::operator=(Window&& other) noexcept
    {
        if (this != &other)
        {
            Destroy();
            m_Impl = std::move(other.m_Impl);
        }
        return *this;
    }

    bool Window::Create(const WindowProperties& properties, std::string* error)
    {
        if (error)
            error->clear();

        if (IsOpen())
        {
            if (error)
                *error = "Window is already open.";
            return false;
        }

        if (properties.Width == 0 || properties.Height == 0)
        {
            if (error)
                *error = "Window dimensions must be greater than zero.";
            return false;
        }

        if (properties.Width > static_cast<std::uint32_t>(std::numeric_limits<int>::max()) ||
            properties.Height > static_cast<std::uint32_t>(std::numeric_limits<int>::max()))
        {
            if (error)
                *error = "Window dimensions exceed the supported range.";
            return false;
        }

        auto implementation = std::make_unique<Impl>();

        if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
        {
            if (error)
                *error = SDL_GetError();
            return false;
        }

        SDL_WindowFlags flags = 0;
        if (properties.Resizable)
            flags |= SDL_WINDOW_RESIZABLE;

        SDL_Window* nativeWindow = SDL_CreateWindow(
            properties.Title.c_str(),
            static_cast<int>(properties.Width),
            static_cast<int>(properties.Height),
            flags);

        if (!nativeWindow)
        {
            if (error)
                *error = SDL_GetError();
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
            return false;
        }

        implementation->NativeWindow = nativeWindow;
        m_Impl = std::move(implementation);
        return true;
    }

    void Window::Destroy() noexcept
    {
        if (!m_Impl)
            return;

        if (m_Impl->NativeWindow)
        {
            SDL_DestroyWindow(m_Impl->NativeWindow);
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }

        m_Impl.reset();
    }

    bool Window::IsOpen() const noexcept
    {
        return m_Impl && m_Impl->NativeWindow;
    }

    void Window::PollEvents(EventQueue& eventQueue)
    {
        SDL_Event event{};
        while (SDL_PollEvent(&event))
        {
            switch (event.type)
            {
                case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
                    eventQueue.Enqueue(std::make_unique<WindowCloseEvent>());
                    break;

                case SDL_EVENT_WINDOW_RESIZED:
                    if (event.window.data1 > 0 && event.window.data2 > 0)
                    {
                        eventQueue.Enqueue(std::make_unique<WindowResizeEvent>(
                            static_cast<std::uint32_t>(event.window.data1),
                            static_cast<std::uint32_t>(event.window.data2)));
                    }
                    break;

                case SDL_EVENT_KEY_DOWN:
                    eventQueue.Enqueue(std::make_unique<KeyPressedEvent>(
                        static_cast<std::int32_t>(event.key.key), event.key.repeat));
                    break;

                case SDL_EVENT_KEY_UP:
                    eventQueue.Enqueue(std::make_unique<KeyReleasedEvent>(
                        static_cast<std::int32_t>(event.key.key)));
                    break;

                case SDL_EVENT_MOUSE_MOTION:
                    eventQueue.Enqueue(std::make_unique<MouseMovedEvent>(
                        event.motion.x, event.motion.y));
                    break;

                case SDL_EVENT_MOUSE_BUTTON_DOWN:
                    eventQueue.Enqueue(std::make_unique<MouseButtonPressedEvent>(
                        event.button.button, event.button.x, event.button.y));
                    break;

                case SDL_EVENT_MOUSE_BUTTON_UP:
                    eventQueue.Enqueue(std::make_unique<MouseButtonReleasedEvent>(
                        event.button.button, event.button.x, event.button.y));
                    break;

                default:
                    break;
            }
        }
    }
}
