#pragma once

#include <Core/Events/EventQueue.h>
#include <Core/Time/FrameClock.h>
#include <Core/Time/TimeStep.h>
#include <Input/Input.h>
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
        [[nodiscard]] const Input& GetInput() const noexcept { return m_Input; }
        [[nodiscard]] InputMapping& GetInputMapping() noexcept { return m_InputMapping; }
        [[nodiscard]] const InputMapping& GetInputMapping() const noexcept { return m_InputMapping; }

    protected:
        virtual void OnUpdate(TimeStep deltaTime);
        virtual void OnEvent(Event& event);
        virtual bool OnNativeEvent(const NativeWindowEvent& event);
        virtual void OnShutdown() noexcept;

    private:
        void ProcessEvents();

        WindowProperties m_WindowProperties;
        FrameClock m_FrameClock;
        Window m_Window;
        Input m_Input;
        InputMapping m_InputMapping;
        EventQueue m_EventQueue;
        bool m_Running = false;
        bool m_Shutdown = false;
    };
}

