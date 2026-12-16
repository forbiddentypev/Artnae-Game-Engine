#pragma once

namespace Artnae
{
    class TimeStep
    {
    public:
        explicit constexpr TimeStep(float seconds) noexcept
            : m_Seconds(seconds)
        {
        }

        [[nodiscard]] constexpr float GetSeconds() const noexcept { return m_Seconds; }
        [[nodiscard]] constexpr float GetMilliseconds() const noexcept { return m_Seconds * 1000.0f; }

    private:
        float m_Seconds;
    };
}
