#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace Mofai::Editor
{
    // Bounded linear undo/redo history for serialized scene snapshots.
    // Selection is stored as ECS entity indices so it can survive a snapshot reload.
    class UndoHistory
    {
    public:
        static constexpr std::size_t DefaultCapacity = 128;

        void Clear() noexcept;
        void SetCapacity(std::size_t capacity) noexcept;
        [[nodiscard]] std::size_t GetCapacity() const noexcept { return m_Capacity; }
        [[nodiscard]] std::size_t GetUndoCount() const noexcept { return m_Cursor; }
        [[nodiscard]] std::size_t GetRedoCount() const noexcept { return m_Records.size() - m_Cursor; }
        [[nodiscard]] bool CanUndo() const noexcept { return m_Cursor > 0; }
        [[nodiscard]] bool CanRedo() const noexcept { return m_Cursor < m_Records.size(); }

        [[nodiscard]] const std::string& GetUndoLabel() const noexcept;
        [[nodiscard]] const std::string& GetRedoLabel() const noexcept;

        // Returns false when the before/after snapshots are identical.
        bool Push(
            std::string label,
            std::string before,
            std::string after,
            std::vector<std::uint32_t> beforeSelection,
            std::vector<std::uint32_t> afterSelection);
        bool Undo(std::string& snapshot, std::vector<std::uint32_t>& selection);
        bool Redo(std::string& snapshot, std::vector<std::uint32_t>& selection);

    private:
        struct Record
        {
            std::string Label;
            std::string Before;
            std::string After;
            std::vector<std::uint32_t> BeforeSelection;
            std::vector<std::uint32_t> AfterSelection;
        };

        std::vector<Record> m_Records;
        std::size_t m_Cursor = 0;
        std::size_t m_Capacity = DefaultCapacity;
    };
}
