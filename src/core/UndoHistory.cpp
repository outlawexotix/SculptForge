#include "core/UndoHistory.hpp"
#include "core/Document.hpp"

#include <algorithm>

namespace sculptforge {

UndoHistory::UndoHistory(std::size_t maxEntries) noexcept
    : m_maxEntries(std::max<std::size_t>(1, maxEntries)) {}

std::uint64_t UndoHistory::currentRevisionId() const noexcept {
    if (m_cursor == 0) {
        return 0;
    }
    return m_entries[m_cursor - 1].revisionId;
}

bool UndoHistory::push(std::vector<VertexDelta> deltas) {
    // Discard non-finite or no-op entries.
    deltas.erase(
        std::remove_if(deltas.begin(), deltas.end(), [](const VertexDelta& d) {
            return !isFinite(d.before) || !isFinite(d.after) || d.before == d.after;
        }),
        deltas.end());

    if (deltas.empty()) {
        return false;
    }

    // Truncate redo branch.
    if (m_cursor < m_entries.size()) {
        // If saved revision lived in the truncated redo branch, it's no longer reachable.
        if (m_savedRevisionId.has_value()) {
            for (std::size_t i = m_cursor; i < m_entries.size(); ++i) {
                if (m_entries[i].revisionId == *m_savedRevisionId) {
                    m_savedRevisionId.reset();
                    break;
                }
            }
        }
        m_entries.erase(m_entries.begin() + static_cast<std::ptrdiff_t>(m_cursor), m_entries.end());
    }

    const std::uint64_t revId = m_nextRevisionId++;
    m_entries.push_back(Entry{revId, std::move(deltas)});
    m_cursor = m_entries.size();

    if (m_entries.size() > m_maxEntries) {
        const std::size_t overflow = m_entries.size() - m_maxEntries;
        if (m_savedRevisionId.has_value()) {
            if (*m_savedRevisionId == 0) {
                m_savedRevisionId.reset();
            } else {
                for (std::size_t i = 0; i < overflow; ++i) {
                    if (m_entries[i].revisionId == *m_savedRevisionId) {
                        m_savedRevisionId.reset();
                        break;
                    }
                }
            }
        }
        m_entries.erase(m_entries.begin(), m_entries.begin() + static_cast<std::ptrdiff_t>(overflow));
        m_cursor = m_entries.size();
    }

    return true;
}

bool UndoHistory::undo(Document& document) {
    if (!canUndo()) {
        return false;
    }
    const Entry& entry = m_entries[m_cursor - 1];
    if (!document.applyVertexDeltas(entry.deltas, false)) {
        return false;
    }
    --m_cursor;
    return true;
}

bool UndoHistory::redo(Document& document) {
    if (!canRedo()) {
        return false;
    }
    const Entry& entry = m_entries[m_cursor];
    if (!document.applyVertexDeltas(entry.deltas, true)) {
        return false;
    }
    ++m_cursor;
    return true;
}

void UndoHistory::clear() noexcept {
    m_entries.clear();
    m_cursor = 0;
    m_savedRevisionId = 0;
}

void UndoHistory::markSaved() noexcept {
    m_savedRevisionId = currentRevisionId();
}

bool UndoHistory::isDirty() const noexcept {
    if (!m_savedRevisionId.has_value()) {
        return true;
    }
    return currentRevisionId() != *m_savedRevisionId;
}

}  // namespace sculptforge
