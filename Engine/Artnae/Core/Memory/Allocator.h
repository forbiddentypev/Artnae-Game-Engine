#pragma once

#include <Core/Memory/MemoryManager.h>

#include <limits>
#include <new>
#include <type_traits>

namespace Artnae
{
    template<typename T>
    class Allocator
    {
    public:
        using value_type = T;
        using is_always_equal = std::true_type;
        using propagate_on_container_move_assignment = std::true_type;

        template<typename U>
        struct rebind
        {
            using other = Allocator<U>;
        };

        Allocator() noexcept = default;

        template<typename U>
        Allocator(const Allocator<U>&) noexcept
        {
        }

        [[nodiscard]] T* allocate(std::size_t count)
        {
            if (count > std::numeric_limits<std::size_t>::max() / sizeof(T))
                throw std::bad_array_new_length();

            return static_cast<T*>(MemoryManager::Allocate(count * sizeof(T), alignof(T)));
        }

        void deallocate(T* memory, std::size_t count) noexcept
        {
            MemoryManager::Deallocate(memory, count * sizeof(T), alignof(T));
        }

        template<typename U>
        [[nodiscard]] bool operator==(const Allocator<U>&) const noexcept
        {
            return true;
        }
    };
}
