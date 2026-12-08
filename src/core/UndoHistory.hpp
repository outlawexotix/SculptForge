#pragma once

#include "core/SubTool.hpp"
#include "core/Transform.hpp"
#include "core/Vec3.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <variant>
#include <vector>

namespace sculptforge {

class Document;

struct VertexDelta {
    std::uint32_t index = 0;
    Vec3 before{};
    Vec3 after{};
};

struct MaskDelta {
    std::uint32_t index = 0;
    float before = 0.0f;
    float after = 0.0f;
};

struct ColorDelta {
    std::uint32_t index = 0;
    Vec3 before{};
    Vec3 after{};
};

struct VertexEditAction {
    std::uint64_t subToolId = 0;  // 0 means active subtool
    std::vector<VertexDelta> deltas;
};

struct MaskEditAction {
    std::uint64_t subToolId = 0;
    std::vector<MaskDelta> deltas;
};

struct ColorEditAction {
    std::uint64_t subToolId = 0;
    std::vector<ColorDelta> deltas;
};

struct TransformEditAction {
    std::uint64_t subToolId = 0;
    Transform before{};
    Transform after{};
};

struct SubToolSnapshotAction {
    std::vector<SubTool> beforeSubTools;
    std::size_t beforeActive = 0;
    std::vector<SubTool> afterSubTools;
    std::size_t afterActive = 0;
};

using UndoAction = std::variant<
    VertexEditAction,
    MaskEditAction,
    ColorEditAction,
    TransformEditAction,
    SubToolSnapshotAction>;

class UndoHistory {
public:
    explicit UndoHistory(std::size_t maxEntries = 128) noexcept;

    bool push(std::vector<VertexDelta> deltas, std::uint64_t subToolId = 0);
    bool pushAction(UndoAction action);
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
        UndoAction action;
    };

    std::size_t m_maxEntries = 128;
    std::vector<Entry> m_entries;
    std::size_t m_cursor = 0;
    std::uint64_t m_nextRevisionId = 1;
    std::optional<std::uint64_t> m_savedRevisionId = 0;

    [[nodiscard]] std::uint64_t currentRevisionId() const noexcept;
    void pushValidatedAction(UndoAction action);
};

}  // namespace sculptforge
