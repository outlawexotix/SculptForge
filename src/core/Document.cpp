#include "core/Document.hpp"

namespace sculptforge {

Document::Document()
    : m_mesh(makeSubdividedSphere(1.0f, 16)),
      m_name("Sphere") {}

Document::Document(Mesh mesh, std::string name)
    : m_mesh(std::move(mesh)),
      m_name(std::move(name)) {
    rebuildDerivedData(m_mesh);
}

void Document::replaceMesh(Mesh mesh, std::string name) {
    m_mesh = std::move(mesh);
    m_name = std::move(name);
    rebuildDerivedData(m_mesh);
    m_history.clear();
    ++m_topologyRevision;
    ++m_geometryRevision;
}

bool Document::applyVertexDeltas(std::span<const VertexDelta> deltas, bool forward) {
    const std::size_t vCount = m_mesh.vertices.size();
    for (const VertexDelta& d : deltas) {
        if (d.index >= vCount) {
            return false;
        }
        const Vec3& target = forward ? d.after : d.before;
        if (!isFinite(target)) {
            return false;
        }
    }

    for (const VertexDelta& d : deltas) {
        m_mesh.vertices[d.index] = forward ? d.after : d.before;
    }

    recomputeBounds(m_mesh);
    recomputeNormals(m_mesh);
    ++m_geometryRevision;
    return true;
}

}  // namespace sculptforge
