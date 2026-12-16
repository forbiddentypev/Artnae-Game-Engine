#pragma once

#include <cstddef>
#include <cstdint>

namespace Artnae
{
    struct MemoryStats
    {
        std::uint64_t CurrentBytes = 0;
        std::uint64_t PeakBytes = 0;
        std::uint64_t TotalAllocations = 0;
        std::uint64_t TotalDeallocations = 0;
    };

    class MemoryManager
    {
    public:
        // Statistics cover allocations made through this interface and Allocator<T>.
        [[nodiscard]] static void* Allocate(
            std::size_t size,
            std::size_t alignment = alignof(std::max_align_t));

        static void Deallocate(
            void* memory,
            std::size_t size,
            std::size_t alignment = alignof(std::max_align_t)) noexcept;

        [[nodiscard]] static MemoryStats GetStats() noexcept;
    };
}
