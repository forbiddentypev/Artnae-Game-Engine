#pragma once

#include <cstdint>
#include <limits>

namespace Artnae
{
    class Registry;

    class Entity
    {
    public:
        constexpr Entity() noexcept = default;

        [[nodiscard]] constexpr std::uint32_t GetIndex() const noexcept { return m_Index; }
        [[nodiscard]] constexpr std::uint32_t GetGeneration() const noexcept { return m_Generation; }
        [[nodiscard]] constexpr explicit operator bool() const noexcept
        {
            return m_Index != InvalidIndex;
        }

        friend constexpr bool operator==(Entity, Entity) noexcept = default;

    private:
        static constexpr std::uint32_t InvalidIndex = std::numeric_limits<std::uint32_t>::max();

        constexpr Entity(std::uint32_t index, std::uint32_t generation) noexcept
            : m_Index(index), m_Generation(generation) {}

        std::uint32_t m_Index = InvalidIndex;
        std::uint32_t m_Generation = 0;

        friend class Registry;
    };
}
