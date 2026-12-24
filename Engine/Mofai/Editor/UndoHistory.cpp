#include "UndoHistory.h"

#include <algorithm>
#include <utility>

namespace Mofai::Editor
{
    void UndoHistory::Clear() noexcept
    {
        m_Records.clear();
        m_Cursor = 0;
    }

    void UndoHistory::SetCapacity(std::size_t capacity) noexcept
    {
        m_Capacity = std::max<std::size_t>(capacity, 1);
        if (m_Records.size() <= m_Capacity)
            return;
        const std::size_t overflow = m_Records.size() - m_Capacity;
        m_Records.erase(m_Records.begin(), m_Records.begin() + static_cast<std::ptrdiff_t>(overflow));
        m_Cursor = m_Cursor > overflow ? m_Cursor - overflow : 0;
    }

    const std::string& UndoHistory::GetUndoLabel() const noexcept
    {
        static const std::string empty;
        return CanUndo() ? m_Records[m_Cursor - 1].Label : empty;
    }

    const std::string& UndoHistory::GetRedoLabel() const noexcept
    {
        static const std::string empty;
        return CanRedo() ? m_Records[m_Cursor].Label : empty;
    }

    bool UndoHistory::Push(
        std::string label,
        std::string before,
        std::string after,
        std::vector<std::uint32_t> beforeSelection,
        std::vector<std::uint32_t> afterSelection)
    {
        if (before == after)
            return false;
        if (m_Cursor < m_Records.size())
            m_Records.erase(m_Records.begin() + static_cast<std::ptrdiff_t>(m_Cursor), m_Records.end());
        m_Records.push_back(Record{
            std::move(label),
            std::move(before),
            std::move(after),
            std::move(beforeSelection),
            std::move(afterSelection)});
        m_Cursor = m_Records.size();
        SetCapacity(m_Capacity);
        return true;
    }

    bool UndoHistory::Undo(std::string& snapshot, std::vector<std::uint32_t>& selection)
    {
        if (!CanUndo())
            return false;
        --m_Cursor;
        snapshot = m_Records[m_Cursor].Before;
        selection = m_Records[m_Cursor].BeforeSelection;
        return true;
    }

    bool UndoHistory::Redo(std::string& snapshot, std::vector<std::uint32_t>& selection)
    {
        if (!CanRedo())
            return false;
        snapshot = m_Records[m_Cursor].After;
        selection = m_Records[m_Cursor].AfterSelection;
        ++m_Cursor;
        return true;
    }
}
