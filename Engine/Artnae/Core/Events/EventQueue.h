#pragma once

#include "Event.h"

#include <Core/Memory/Allocator.h>

#include <cstddef>
#include <deque>
#include <memory>
#include <mutex>
#include <vector>

namespace Artnae
{
    class EventQueue
    {
    public:
        EventQueue() = default;
        EventQueue(const EventQueue&) = delete;
        EventQueue& operator=(const EventQueue&) = delete;

        void Enqueue(std::unique_ptr<Event> event);
        [[nodiscard]] std::unique_ptr<Event> TryDequeue();
        [[nodiscard]] std::vector<std::unique_ptr<Event>> Drain();
        [[nodiscard]] bool IsEmpty() const;
        [[nodiscard]] std::size_t Size() const;

    private:
        mutable std::mutex m_Mutex;
        std::deque<std::unique_ptr<Event>, Allocator<std::unique_ptr<Event>>> m_Events;
    };
}
