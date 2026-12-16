#include "MemoryManager.h"

#include <atomic>
#include <bit>
#include <new>
#include <stdexcept>

namespace Artnae
{
    namespace
    {
        std::atomic<std::uint64_t> s_CurrentBytes = 0;
        std::atomic<std::uint64_t> s_PeakBytes = 0;
        std::atomic<std::uint64_t> s_TotalAllocations = 0;
        std::atomic<std::uint64_t> s_TotalDeallocations = 0;

        void RecordAllocation(std::size_t size) noexcept
        {
            const auto current = s_CurrentBytes.fetch_add(size, std::memory_order_relaxed) + size;
            s_TotalAllocations.fetch_add(1, std::memory_order_relaxed);

            auto peak = s_PeakBytes.load(std::memory_order_relaxed);
            while (peak < current && !s_PeakBytes.compare_exchange_weak(
                peak, current, std::memory_order_relaxed, std::memory_order_relaxed))
            {
            }
        }
    }

    void* MemoryManager::Allocate(std::size_t size, std::size_t alignment)
    {
        if (alignment == 0 || !std::has_single_bit(alignment))
            throw std::invalid_argument("Allocation alignment must be a nonzero power of two.");

        const std::size_t allocationSize = size == 0 ? 1 : size;
        void* memory = nullptr;
        if (alignment > __STDCPP_DEFAULT_NEW_ALIGNMENT__)
            memory = ::operator new(allocationSize, std::align_val_t{alignment});
        else
            memory = ::operator new(allocationSize);

        RecordAllocation(size);
        return memory;
    }

    void MemoryManager::Deallocate(void* memory, std::size_t size, std::size_t alignment) noexcept
    {
        if (!memory)
            return;

        if (alignment > __STDCPP_DEFAULT_NEW_ALIGNMENT__)
            ::operator delete(memory, std::align_val_t{alignment});
        else
            ::operator delete(memory);

        s_CurrentBytes.fetch_sub(size, std::memory_order_relaxed);
        s_TotalDeallocations.fetch_add(1, std::memory_order_relaxed);
    }

    MemoryStats MemoryManager::GetStats() noexcept
    {
        return {
            s_CurrentBytes.load(std::memory_order_relaxed),
            s_PeakBytes.load(std::memory_order_relaxed),
            s_TotalAllocations.load(std::memory_order_relaxed),
            s_TotalDeallocations.load(std::memory_order_relaxed)
        };
    }
}
