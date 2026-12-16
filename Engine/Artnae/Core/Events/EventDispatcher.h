#pragma once

#include "Event.h"

#include <functional>
#include <type_traits>
#include <utility>

namespace Artnae
{
    class EventDispatcher
    {
    public:
        explicit EventDispatcher(Event& event) noexcept
            : m_Event(event)
        {
        }

        template<typename TEvent, typename TCallback>
        bool Dispatch(TCallback&& callback)
        {
            static_assert(std::is_base_of_v<Event, TEvent>, "TEvent must derive from Event");

            if (m_Event.GetEventType() != TEvent::GetStaticType())
                return false;

            m_Event.Handled = static_cast<bool>(std::invoke(
                std::forward<TCallback>(callback), static_cast<TEvent&>(m_Event)));
            return true;
        }

    private:
        Event& m_Event;
    };
}
