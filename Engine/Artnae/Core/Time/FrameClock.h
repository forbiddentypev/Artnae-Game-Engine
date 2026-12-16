#pragma once

#include <Core/Time/TimeStep.h>

#include <chrono>

namespace Artnae
{
    class FrameClock
    {
    public:
        using Clock = std::chrono::steady_clock;

        FrameClock() noexcept
            : m_PreviousFrame(Clock::now())
        {
        }

        void Reset() noexcept
        {
            m_PreviousFrame = Clock::now();
        }

        [[nodiscard]] TimeStep Tick() noexcept
        {
            const auto now = Clock::now();
            const std::chrono::duration<float> elapsed = now - m_PreviousFrame;
            m_PreviousFrame = now;
            return TimeStep(elapsed.count());
        }

    private:
        Clock::time_point m_PreviousFrame;
    };
}
