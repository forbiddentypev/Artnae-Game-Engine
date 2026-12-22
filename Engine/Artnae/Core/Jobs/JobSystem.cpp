#include "JobSystem.h"

#include <exception>

namespace Artnae
{
    JobSystem::JobSystem(std::size_t workerCount)
    {
        if (workerCount == 0)
        {
            const unsigned int hardwareCount = std::thread::hardware_concurrency();
            const std::size_t available = hardwareCount > 1 ? hardwareCount - 1u : 1u;
            workerCount = std::clamp<std::size_t>(available, 1u, 8u);
        }
        m_Workers.reserve(workerCount);
        try
        {
            for (std::size_t index = 0; index < workerCount; ++index)
                m_Workers.emplace_back([this] { WorkerLoop(); });
        }
        catch (...)
        {
            Shutdown();
            throw;
        }
    }

    JobSystem::~JobSystem()
    {
        Shutdown();
    }

    void JobSystem::WaitIdle()
    {
        std::unique_lock lock(m_Mutex);
        m_Idle.wait(lock, [this] { return m_Tasks.empty() && m_ActiveTasks == 0; });
    }

    void JobSystem::Shutdown()
    {
        std::lock_guard shutdownLock(m_ShutdownMutex);
        {
            std::lock_guard lock(m_Mutex);
            m_Accepting = false;
            m_StopRequested = true;
        }
        m_WorkAvailable.notify_all();
        for (std::thread& worker : m_Workers)
            if (worker.joinable())
                worker.join();
        m_Workers.clear();
    }

    std::size_t JobSystem::GetPendingTaskCount() const
    {
        std::lock_guard lock(m_Mutex);
        return m_Tasks.size();
    }

    bool JobSystem::IsAccepting() const
    {
        std::lock_guard lock(m_Mutex);
        return m_Accepting;
    }

    void JobSystem::WorkerLoop()
    {
        for (;;)
        {
            std::function<void()> task;
            {
                std::unique_lock lock(m_Mutex);
                m_WorkAvailable.wait(lock, [this] {
                    return m_StopRequested || !m_Tasks.empty();
                });
                if (m_Tasks.empty())
                {
                    if (m_StopRequested)
                        return;
                    continue;
                }
                task = std::move(m_Tasks.front());
                m_Tasks.pop();
                ++m_ActiveTasks;
            }

            try
            {
                task();
            }
            catch (...)
            {
                // packaged_task captures exceptions for its future. This protects the worker from
                // unexpected non-packaged internal tasks if that queue changes in the future.
            }

            {
                std::lock_guard lock(m_Mutex);
                --m_ActiveTasks;
                if (m_Tasks.empty() && m_ActiveTasks == 0)
                    m_Idle.notify_all();
            }
        }
    }
}
