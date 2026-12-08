#pragma once

#include "core/Mesh.hpp"
#include "core/UndoHistory.hpp"

#include <cstdint>
#include <span>
#include <string>

namespace sculptforge {

class Document {
public:
    Document();
    Document(Mesh mesh, std::string name);

    [[nodiscard]] const Mesh& mesh() const noexcept { return m_mesh; }
    [[nodiscard]] Mesh& mesh() noexcept { return m_mesh; }

    [[nodiscard]] const std::string& name() const noexcept { return m_name; }
    void setName(std::string name) { m_name = std::move(name); }

    [[nodiscard]] UndoHistory& history() noexcept { return m_history; }
    [[nodiscard]] const UndoHistory& history() const noexcept { return m_history; }

    [[nodiscard]] bool isDirty() const noexcept { return m_history.isDirty(); }
    void markSaved() noexcept { m_history.markSaved(); }

    [[nodiscard]] std::uint64_t geometryRevision() const noexcept { return m_geometryRevision; }
    [[nodiscard]] std::uint64_t topologyRevision() const noexcept { return m_topologyRevision; }
    void notifyGeometryChanged() noexcept { ++m_geometryRevision; }

    void replaceMesh(Mesh mesh, std::string name);
    bool applyVertexDeltas(std::span<const VertexDelta> deltas, bool forward);

private:
    Mesh m_mesh;
    std::string m_name = "Untitled";
    UndoHistory m_history;
    std::uint64_t m_geometryRevision = 1;
    std::uint64_t m_topologyRevision = 1;
};

}  // namespace sculptforge
