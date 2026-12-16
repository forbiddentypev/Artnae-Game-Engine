
#include "Application.h"

#include <Core/Events/EventDispatcher.h>
#include <Core/Logging/Logger.h>

#include <chrono>
#include <string>
#include <thread>
#include <utility>

namespace Artnae
{
    Application::Application(WindowProperties windowProperties)
        : m_WindowProperties(std::move(windowProperties))
    {
        Logger::Init();
        ARTNAE_CORE_INFO("Artnae Engine initialized.");
    }

    Application::~Application()
    {
        Shutdown();
    }

    bool Application::Run()
    {
        if (m_Running || m_Shutdown)
        {
            ARTNAE_CORE_ERROR("Application cannot be run in its current state.");
            return false;
        }

        std::string error;
        if (!m_Window.Create(m_WindowProperties, &error))
        {
            ARTNAE_CORE_ERROR("Failed to create application window: {}", error);
            return false;
        }

        m_Running = true;
        ARTNAE_CORE_INFO("Application started.");

        using Clock = std::chrono::steady_clock;
        auto previousFrameTime = Clock::now();

        while (m_Running)
        {
            m_Input.BeginFrame();
            Window::PollEvents(m_EventQueue);
            ProcessEvents();

            if (!m_Running)
                break;

            const auto currentFrameTime = Clock::now();
            const std::chrono::duration<float> elapsed = currentFrameTime - previousFrameTime;
            previousFrameTime = currentFrameTime;

            OnUpdate(TimeStep(elapsed.count()));
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }

        Shutdown();
        return true;
    }

    void Application::Close() noexcept
    {
        m_Running = false;
    }

    void Application::OnUpdate(TimeStep)
    {
    }

    void Application::OnEvent(Event&)
    {
    }

    void Application::ProcessEvents()
    {
        for (auto& event : m_EventQueue.Drain())
        {
            m_Input.ProcessEvent(*event);
            OnEvent(*event);

            if (!m_Running)
                break;

            if (event->Handled)
                continue;

            EventDispatcher dispatcher(*event);
            dispatcher.Dispatch<WindowCloseEvent>([this](WindowCloseEvent&) {
                Close();
                return true;
            });

            if (!m_Running)
                break;
        }
    }

    void Application::Shutdown()
    {
        if (m_Shutdown)
            return;

        m_Running = false;
        m_Window.Destroy();
        if (Logger::IsInitialized())
        {
            ARTNAE_CORE_INFO("Application shutting down.");
            Logger::Shutdown();
        }
        m_Shutdown = true;
    }
}

