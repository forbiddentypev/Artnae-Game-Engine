#include <Core/Core.h>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <memory>

TEST_CASE("TimeStep reports seconds and milliseconds")
{
    constexpr Artnae::TimeStep step(0.025f);
    REQUIRE(step.GetSeconds() == 0.025f);
    REQUIRE(step.GetMilliseconds() == 25.0f);
}

TEST_CASE("EventQueue preserves event order and typed event data")
{
    Artnae::EventQueue queue;
    queue.Enqueue(std::make_unique<Artnae::KeyPressedEvent>(Artnae::KeyCode::A));
    queue.Enqueue(std::make_unique<Artnae::WindowResizeEvent>(800, 600));

    auto first = queue.TryDequeue();
    REQUIRE(first);
    REQUIRE(first->GetEventType() == Artnae::EventType::KeyPressed);
    REQUIRE(queue.Size() == 1);

    auto remaining = queue.Drain();
    REQUIRE(remaining.size() == 1);
    const auto* resize = dynamic_cast<const Artnae::WindowResizeEvent*>(remaining.front().get());
    REQUIRE(resize != nullptr);
    REQUIRE(resize->GetWidth() == 800);
    REQUIRE(resize->GetHeight() == 600);
    REQUIRE(queue.IsEmpty());
}

TEST_CASE("MemoryManager honors requested alignment and tracks allocation lifetime")
{
    constexpr std::size_t size = 128;
    constexpr std::size_t alignment = 64;
    void* memory = Artnae::MemoryManager::Allocate(size, alignment);
    REQUIRE(memory != nullptr);
    REQUIRE(reinterpret_cast<std::uintptr_t>(memory) % alignment == 0);

    Artnae::MemoryManager::Deallocate(memory, size, alignment);
}
