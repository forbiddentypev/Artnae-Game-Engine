#pragma once

#include <algorithm>
#include <condition_variable>
#include <cstddef>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <queue>
#include <stdexcept>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

namespace Artnae
{
    // Fixed-size CPU task queue. Shutdown stops accepting work, drains queued jobs, then joins workers.
    // Jobs should not synchronously wait for child jobs submitted to the same saturated JobSystem.
    class JobSystem final
    {
    public:
        // A zero count chooses a conservative worker count based on available hardware concurrency.
        explicit JobSystem(std::size_t workerCount = 0);
        ~JobSystem();

        JobSystem(const JobSystem&) = delete;
        JobSystem& operator=(const JobSystem&) = delete;

        template<typename Function>
        [[nodiscard]] auto Submit(Function&& function)
            -> std::future<std::invoke_result_t<std::decay_t<Function>&>>
        {
            using Result = std::invoke_result_t<std::decay_t<Function>&>;
            auto task = std::make_shared<std::packaged_task<Result()>>(
                std::forward<Function>(function));
            std::future<Result> completion = task->get_future();
            {
                std::lock_guard lock(m_Mutex);
                if (!m_Accepting)
                    throw std::runtime_error("Cannot submit a job after JobSystem shutdown has started.");
                m_Tasks.emplace([task] { (*task)(); });
            }
            m_WorkAvailable.notify_one();
            return completion;
        }

        // Blocks until all queued and currently running jobs complete.
        void WaitIdle();
        // Stops submissions, finishes queued work, and joins all workers. Safe to call repeatedly.
        void Shutdown();

        [[nodiscard]] std::size_t GetWorkerCount() const noexcept { return m_Workers.size(); }
        [[nodiscard]] std::size_t GetPendingTaskCount() const;
        [[nodiscard]] bool IsAccepting() const;

    private:
        void WorkerLoop();

        mutable std::mutex m_Mutex;
        std::mutex m_ShutdownMutex;
        std::condition_variable m_WorkAvailable;
        std::condition_variable m_Idle;
        std::queue<std::function<void()>> m_Tasks;
        std::vector<std::thread> m_Workers;
        std::size_t m_ActiveTasks = 0;
        bool m_Accepting = true;
        bool m_StopRequested = false;
    };
}
