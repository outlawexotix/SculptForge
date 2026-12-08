#pragma once

#include "core/Vec3.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace sculptforge {

class Document;

struct VertexDelta {
    std::uint32_t index = 0;
    Vec3 before{};
    Vec3 after{};
};

class UndoHistory {
public:
    explicit UndoHistory(std::size_t maxEntries = 128) noexcept;

    bool push(std::vector<VertexDelta> deltas);
    bool undo(Document& document);
    bool redo(Document& document);
    void clear() noexcept;

    void markSaved() noexcept;
    [[nodiscard]] bool isDirty() const noexcept;

    [[nodiscard]] bool canUndo() const noexcept { return m_cursor > 0; }
    [[nodiscard]] bool canRedo() const noexcept { return m_cursor < m_entries.size(); }
    [[nodiscard]] std::size_t entryCount() const noexcept { return m_entries.size(); }
    [[nodiscard]] std::size_t cursor() const noexcept { return m_cursor; }

private:
    struct Entry {
        std::uint64_t revisionId = 0;
        std::vector<VertexDelta> deltas;
    };

    std::size_t m_maxEntries = 128;
    std::vector<Entry> m_entries;
    std::size_t m_cursor = 0;
    std::uint64_t m_nextRevisionId = 1;
    std::optional<std::uint64_t> m_savedRevisionId = 0;

    [[nodiscard]] std::uint64_t currentRevisionId() const noexcept;
};

}  // namespace sculptforge
