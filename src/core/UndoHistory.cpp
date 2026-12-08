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

bool UndoHistory::push(std::vector<VertexDelta> deltas, std::uint64_t subToolId) {
    return pushAction(VertexEditAction{subToolId, std::move(deltas)});
}

bool UndoHistory::pushAction(UndoAction action) {
    if (auto* vEdit = std::get_if<VertexEditAction>(&action)) {
        vEdit->deltas.erase(
            std::remove_if(vEdit->deltas.begin(), vEdit->deltas.end(), [](const VertexDelta& d) {
                return !isFinite(d.before) || !isFinite(d.after) || d.before == d.after;
            }),
            vEdit->deltas.end());
        if (vEdit->deltas.empty()) {
            return false;
        }
    } else if (auto* mEdit = std::get_if<MaskEditAction>(&action)) {
        mEdit->deltas.erase(
            std::remove_if(mEdit->deltas.begin(), mEdit->deltas.end(), [](const MaskDelta& d) {
                return !std::isfinite(d.before) || !std::isfinite(d.after) || d.before == d.after;
            }),
            mEdit->deltas.end());
        if (mEdit->deltas.empty()) {
            return false;
        }
    } else if (auto* cEdit = std::get_if<ColorEditAction>(&action)) {
        cEdit->deltas.erase(
            std::remove_if(cEdit->deltas.begin(), cEdit->deltas.end(), [](const ColorDelta& d) {
                return !isFinite(d.before) || !isFinite(d.after) || d.before == d.after;
            }),
            cEdit->deltas.end());
        if (cEdit->deltas.empty()) {
            return false;
        }
    } else if (const auto* tEdit = std::get_if<TransformEditAction>(&action)) {
        if (!tEdit->before.isFinite() || !tEdit->after.isFinite() || tEdit->before == tEdit->after) {
            return false;
        }
    } else if (const auto* sEdit = std::get_if<SubToolSnapshotAction>(&action)) {
        if (sEdit->beforeSubTools.empty() || sEdit->afterSubTools.empty()) {
            return false;
        }
    }

    pushValidatedAction(std::move(action));
    return true;
}

void UndoHistory::pushValidatedAction(UndoAction action) {
    if (m_cursor < m_entries.size()) {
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
    m_entries.push_back(Entry{revId, std::move(action)});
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
}

bool UndoHistory::undo(Document& document) {
    if (!canUndo()) {
        return false;
    }
    const Entry& entry = m_entries[m_cursor - 1];
    if (!document.applyUndoAction(entry.action, false)) {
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
    if (!document.applyUndoAction(entry.action, true)) {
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
