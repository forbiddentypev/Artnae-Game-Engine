
#include "Application.h"

#include <Core/Logging/Logger.h>

namespace Artnae
{
    Application::Application()
    {
        Logger::Init();
        ARTNAE_CORE_INFO("Artnae Engine initialized.");
    }

    Application::~Application()
    {
        Shutdown();
    }

    void Application::Run()
    {
        ARTNAE_CORE_INFO("Application started.");

        while (m_Running)
        {
            // Main loop.
            // Future subsystems will be updated here.
            m_Running = false;
        }
    }

    void Application::Shutdown()
    {
        if (!m_Running && !Logger::IsInitialized())
            return;

        m_Running = false;

        ARTNAE_CORE_INFO("Application shutting down.");
        Logger::Shutdown();
    }
}

