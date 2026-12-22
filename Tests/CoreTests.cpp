#include <Core/Core.h>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <atomic>
#include <future>
#include <latch>
#include <memory>
#include <mutex>
#include <set>
#include <stdexcept>
#include <thread>
#include <vector>

TEST_CASE("TimeStep reports seconds and milliseconds")
{
    constexpr Mofai::TimeStep step(0.025f);
    REQUIRE(step.GetSeconds() == 0.025f);
    REQUIRE(step.GetMilliseconds() == 25.0f);
}

TEST_CASE("EventQueue preserves event order and typed event data")
{
    Mofai::EventQueue queue;
    queue.Enqueue(std::make_unique<Mofai::KeyPressedEvent>(Mofai::KeyCode::A));
    queue.Enqueue(std::make_unique<Mofai::WindowResizeEvent>(800, 600));

    auto first = queue.TryDequeue();
    REQUIRE(first);
    REQUIRE(first->GetEventType() == Mofai::EventType::KeyPressed);
    REQUIRE(queue.Size() == 1);

    auto remaining = queue.Drain();
    REQUIRE(remaining.size() == 1);
    const auto* resize = dynamic_cast<const Mofai::WindowResizeEvent*>(remaining.front().get());
    REQUIRE(resize != nullptr);
    REQUIRE(resize->GetWidth() == 800);
    REQUIRE(resize->GetHeight() == 600);
    REQUIRE(queue.IsEmpty());
}

TEST_CASE("MemoryManager honors requested alignment and tracks allocation lifetime")
{
    constexpr std::size_t size = 128;
    constexpr std::size_t alignment = 64;
    void* memory = Mofai::MemoryManager::Allocate(size, alignment);
    REQUIRE(memory != nullptr);
    REQUIRE(reinterpret_cast<std::uintptr_t>(memory) % alignment == 0);

    Mofai::MemoryManager::Deallocate(memory, size, alignment);
}

TEST_CASE("JobSystem executes work concurrently and synchronizes completion")
{
    Mofai::JobSystem jobs(4);
    REQUIRE(jobs.GetWorkerCount() == 4);
    std::atomic<int> total = 0;
    std::mutex workerIdsMutex;
    std::set<std::thread::id> workerIds;
    std::vector<std::future<int>> completions;
    std::latch workersStarted(4);
    std::latch releaseWorkers(1);
    for (int index = 0; index < 4; ++index)
    {
        completions.push_back(jobs.Submit([&, index] {
            {
                std::lock_guard lock(workerIdsMutex);
                workerIds.insert(std::this_thread::get_id());
            }
            workersStarted.count_down();
            releaseWorkers.wait();
            total.fetch_add(index + 1, std::memory_order_relaxed);
            return index * index;
        }));
    }
    workersStarted.wait();
    releaseWorkers.count_down();
    REQUIRE(workerIds.size() == 4);
    for (int index = 4; index < 64; ++index)
    {
        completions.push_back(jobs.Submit([&, index] {
            {
                std::lock_guard lock(workerIdsMutex);
                workerIds.insert(std::this_thread::get_id());
            }
            total.fetch_add(index + 1, std::memory_order_relaxed);
            return index * index;
        }));
    }
    jobs.WaitIdle();
    REQUIRE(total.load(std::memory_order_relaxed) == 2080);
    REQUIRE(workerIds.size() == jobs.GetWorkerCount());
    REQUIRE(jobs.GetPendingTaskCount() == 0);
    for (int index = 0; index < 64; ++index)
        REQUIRE(completions[static_cast<std::size_t>(index)].get() == index * index);
}

TEST_CASE("JobSystem propagates task failures and drains work on shutdown")
{
    Mofai::JobSystem jobs(2);
    auto failure = jobs.Submit([]() -> int { throw std::runtime_error("job failure"); });
    REQUIRE_THROWS_AS(failure.get(), std::runtime_error);

    std::atomic<int> completed = 0;
    std::vector<std::future<void>> completions;
    for (int index = 0; index < 200; ++index)
        completions.push_back(jobs.Submit([&] { completed.fetch_add(1, std::memory_order_relaxed); }));
    jobs.Shutdown();
    REQUIRE(completed.load(std::memory_order_relaxed) == 200);
    REQUIRE_FALSE(jobs.IsAccepting());
    REQUIRE(jobs.GetWorkerCount() == 0);
    for (auto& completion : completions)
        REQUIRE_NOTHROW(completion.get());
    REQUIRE_THROWS_AS(jobs.Submit([] {}), std::runtime_error);
    jobs.Shutdown();
}

TEST_CASE("Default JobSystem worker count stays bounded and nonzero")
{
    Mofai::JobSystem jobs;
    REQUIRE(jobs.GetWorkerCount() >= 1);
    REQUIRE(jobs.GetWorkerCount() <= 8);
    REQUIRE(jobs.Submit([] { return 42; }).get() == 42);
}
