#pragma once

#include <Core/Events/EventQueue.h>
#include <Window/Window.h>

namespace Artnae
{
    class Application
    {
    public:
        explicit Application(WindowProperties windowProperties = {});
        virtual ~Application();

        Application(const Application&) = delete;
        Application& operator=(const Application&) = delete;

        [[nodiscard]] bool Run();
        void Close() noexcept;
        void Shutdown();

        [[nodiscard]] Window& GetWindow() noexcept { return m_Window; }
        [[nodiscard]] EventQueue& GetEventQueue() noexcept { return m_EventQueue; }

    protected:
        virtual void OnUpdate(float deltaSeconds);
        virtual void OnEvent(Event& event);

    private:
        void ProcessEvents();

        WindowProperties m_WindowProperties;
        Window m_Window;
        EventQueue m_EventQueue;
        bool m_Running = false;
        bool m_Shutdown = false;
    };
}

