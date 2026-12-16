#include "Event.h"

#include "EventQueue.h"

#include <utility>

namespace Artnae
{
    bool Event::IsInCategory(EventCategory category) const noexcept
    {
        const auto flags = static_cast<std::uint32_t>(GetCategoryFlags());
        const auto requested = static_cast<std::uint32_t>(category);
        return (flags & requested) == requested;
    }

    void EventQueue::Enqueue(std::unique_ptr<Event> event)
    {
        if (!event)
            return;

        std::lock_guard lock(m_Mutex);
        m_Events.push_back(std::move(event));
    }

    std::unique_ptr<Event> EventQueue::TryDequeue()
    {
        std::lock_guard lock(m_Mutex);
        if (m_Events.empty())
            return {};

        auto event = std::move(m_Events.front());
        m_Events.pop_front();
        return event;
    }

    std::vector<std::unique_ptr<Event>> EventQueue::Drain()
    {
        std::lock_guard lock(m_Mutex);
        std::vector<std::unique_ptr<Event>> events;
        events.reserve(m_Events.size());
        while (!m_Events.empty())
        {
            events.push_back(std::move(m_Events.front()));
            m_Events.pop_front();
        }
        return events;
    }

    bool EventQueue::IsEmpty() const
    {
        std::lock_guard lock(m_Mutex);
        return m_Events.empty();
    }

    std::size_t EventQueue::Size() const
    {
        std::lock_guard lock(m_Mutex);
        return m_Events.size();
    }
}
