#include "core/Document.hpp"
#include "core/Remesh.hpp"
#include "core/Subdivision.hpp"
#include "core/UvUnwrap.hpp"

#include <algorithm>
#include <cmath>

namespace sculptforge {

Document::Document() {
    SubTool st;
    st.id = 1;
    st.name = "Sphere";
    st.mesh = makeSubdividedSphere(1.0f, 16);
    m_subTools.push_back(std::move(st));
    m_activeSubToolIndex = 0;
    m_nextSubToolId = 2;
    m_name = "Sphere";
}

Document::Document(Mesh mesh, std::string name)
    : m_name(std::move(name)) {
    rebuildDerivedData(mesh);
    SubTool st;
    st.id = 1;
    st.name = m_name;
    st.mesh = std::move(mesh);
    m_subTools.push_back(std::move(st));
    m_activeSubToolIndex = 0;
    m_nextSubToolId = 2;
}

SubTool* Document::findSubToolById(std::uint64_t id) noexcept {
    for (SubTool& st : m_subTools) {
        if (st.id == id) {
            return &st;
        }
    }
    return nullptr;
}

const SubTool* Document::findSubToolById(std::uint64_t id) const noexcept {
    for (const SubTool& st : m_subTools) {
        if (st.id == id) {
            return &st;
        }
    }
    return nullptr;
}

bool Document::setActiveSubTool(std::size_t index) noexcept {
    if (index >= m_subTools.size()) {
        return false;
    }
    if (m_activeSubToolIndex != index) {
        m_activeSubToolIndex = index;
        ++m_sceneRevision;
    }
    return true;
}

bool Document::setSubToolVisible(std::size_t index, bool visible) noexcept {
    if (index >= m_subTools.size()) {
        return false;
    }
    if (m_subTools[index].visible != visible) {
        m_subTools[index].visible = visible;
        ++m_sceneRevision;
    }
    return true;
}

std::uint64_t Document::addSubTool(Mesh mesh, std::string name, bool recordUndo,
                                  const Transform& initialTransform) {
    rebuildDerivedData(mesh);
    std::vector<SubTool> before = recordUndo ? m_subTools : std::vector<SubTool>{};
    const std::size_t beforeActive = m_activeSubToolIndex;

    SubTool st;
    st.id = m_nextSubToolId++;
    st.name = std::move(name);
    st.transform = initialTransform;
    st.mesh = std::move(mesh);
    m_subTools.push_back(std::move(st));
    m_activeSubToolIndex = m_subTools.size() - 1;
    ++m_sceneRevision;

    if (recordUndo) {
        m_history.pushAction(SubToolSnapshotAction{
            std::move(before), beforeActive, m_subTools, m_activeSubToolIndex});
    }
    return m_subTools.back().id;
}

bool Document::duplicateActiveSubTool(bool recordUndo) {
    if (m_subTools.empty()) {
        return false;
    }
    std::vector<SubTool> before = recordUndo ? m_subTools : std::vector<SubTool>{};
    const std::size_t beforeActive = m_activeSubToolIndex;

    SubTool copy = activeSubTool();
    copy.id = m_nextSubToolId++;
    copy.name += " Copy";
    copy.transform.position.x += 0.35f;
    ++copy.topologyRevision;
    ++copy.geometryRevision;

    m_subTools.push_back(std::move(copy));
    m_activeSubToolIndex = m_subTools.size() - 1;
    ++m_sceneRevision;

    if (recordUndo) {
        m_history.pushAction(SubToolSnapshotAction{
            std::move(before), beforeActive, m_subTools, m_activeSubToolIndex});
    }
    return true;
}

bool Document::removeActiveSubTool(bool recordUndo) {
    if (m_subTools.size() <= 1) {
        return false;
    }
    std::vector<SubTool> before = recordUndo ? m_subTools : std::vector<SubTool>{};
    const std::size_t beforeActive = m_activeSubToolIndex;

    m_subTools.erase(m_subTools.begin() + static_cast<std::ptrdiff_t>(m_activeSubToolIndex));
    if (m_activeSubToolIndex >= m_subTools.size()) {
        m_activeSubToolIndex = m_subTools.size() - 1;
    }
    ++m_sceneRevision;

    if (recordUndo) {
        m_history.pushAction(SubToolSnapshotAction{
            std::move(before), beforeActive, m_subTools, m_activeSubToolIndex});
    }
    return true;
}

bool Document::setActiveSubToolTransform(const Transform& transform, bool recordUndo) {
    if (!transform.isFinite() || m_subTools.empty()) {
        return false;
    }
    SubTool& active = activeSubTool();
    if (active.transform == transform) {
        return false;
    }
    const Transform before = active.transform;
    active.transform = transform;
    ++m_sceneRevision;

    if (recordUndo) {
        m_history.pushAction(TransformEditAction{active.id, before, transform});
    }
    return true;
}

bool Document::subdivideActiveSubTool(bool recordUndo) {
    if (m_subTools.empty()) {
        return false;
    }
    SubTool& active = activeSubTool();
    if (active.mesh.empty() || active.mesh.triangleCount() * 4u > 1000000u) {
        return false;
    }

    std::vector<SubTool> before = recordUndo ? m_subTools : std::vector<SubTool>{};
    const std::size_t beforeActive = m_activeSubToolIndex;

    // Bake any existing sculpt layers into base geometry before subdividing.
    if (!active.layers.empty()) {
        active.evaluateLayers();
        active.layers.clear();
        active.layerBaseVertices.clear();
        active.activeLayerIndex.reset();
    }

    // Ensure level stack is initialized and step to the highest level before adding a new one.
    if (active.subdivLevels.empty()) {
        active.subdivLevels.push_back(SubdivisionLevel{active.mesh, {}});
        active.activeSubdivLevel = 0;
    } else if (active.activeSubdivLevel + 1 < active.subdivLevels.size()) {
        setActiveSubdivisionLevel(active.subdivLevels.size() - 1);
    } else {
        active.subdivLevels[active.activeSubdivLevel].mesh = active.mesh;
    }

    SubdivisionResult res = subdivideMesh(active.mesh);
    if (res.fineMesh.empty()) {
        return false;
    }

    active.subdivLevels.push_back(SubdivisionLevel{res.fineMesh, std::move(res.edgeParents)});
    active.activeSubdivLevel = active.subdivLevels.size() - 1;
    active.mesh = active.subdivLevels[active.activeSubdivLevel].mesh;
    ++active.topologyRevision;
    ++active.geometryRevision;
    ++m_sceneRevision;

    if (recordUndo) {
        m_history.pushAction(SubToolSnapshotAction{
            std::move(before), beforeActive, m_subTools, m_activeSubToolIndex});
    }
    return true;
}

bool Document::setActiveSubdivisionLevel(std::size_t targetLevel) {
    if (m_subTools.empty()) {
        return false;
    }
    SubTool& active = activeSubTool();
    if (active.subdivLevels.empty() || targetLevel >= active.subdivLevels.size() ||
        targetLevel == active.activeSubdivLevel) {
        return false;
    }

    const std::size_t curLevel = active.activeSubdivLevel;
    const Mesh prevMesh = active.subdivLevels[curLevel].mesh;
    active.subdivLevels[curLevel].mesh = active.mesh;

    if (targetLevel > curLevel) {
        // Propagate coarse edits upward level by level.
        Mesh prevStepCoarse = prevMesh;
        for (std::size_t lv = curLevel; lv < targetLevel; ++lv) {
            const Mesh& newCoarse = active.subdivLevels[lv].mesh;
            Mesh nextPrev = active.subdivLevels[lv + 1].mesh;
            propagateCoarseToFine(prevStepCoarse,
                                  newCoarse,
                                  active.subdivLevels[lv + 1].edgeParents,
                                  active.subdivLevels[lv + 1].mesh);
            prevStepCoarse = std::move(nextPrev);
        }
    } else {
        // Project fine edits downward level by level.
        for (std::size_t lv = curLevel; lv > targetLevel; --lv) {
            projectFineToCoarse(active.subdivLevels[lv].mesh, active.subdivLevels[lv - 1].mesh);
        }
    }

    active.activeSubdivLevel = targetLevel;
    active.mesh = active.subdivLevels[targetLevel].mesh;
    ++active.topologyRevision;
    ++active.geometryRevision;
    ++m_sceneRevision;
    return true;
}

bool Document::remeshActiveSubTool(std::uint32_t resolution, bool recordUndo) {
    if (m_subTools.empty()) {
        return false;
    }
    SubTool& active = activeSubTool();
    if (active.mesh.empty()) {
        return false;
    }

    std::vector<SubTool> before = recordUndo ? m_subTools : std::vector<SubTool>{};
    const std::size_t beforeActive = m_activeSubToolIndex;

    if (!active.layers.empty()) {
        active.evaluateLayers();
        active.layers.clear();
        active.layerBaseVertices.clear();
        active.activeLayerIndex.reset();
    }

    Mesh remeshed = voxelRemesh(active.mesh, resolution);
    if (remeshed.empty()) {
        return false;
    }

    active.subdivLevels.clear();
    active.activeSubdivLevel = 0;
    active.mesh = std::move(remeshed);
    ++active.topologyRevision;
    ++active.geometryRevision;
    ++m_sceneRevision;

    if (recordUndo) {
        m_history.pushAction(SubToolSnapshotAction{
            std::move(before), beforeActive, m_subTools, m_activeSubToolIndex});
    }
    return true;
}

bool Document::decimateActiveSubTool(float targetRatio, bool recordUndo) {
    if (m_subTools.empty()) {
        return false;
    }
    SubTool& active = activeSubTool();
    if (active.mesh.empty()) {
        return false;
    }

    std::vector<SubTool> before = recordUndo ? m_subTools : std::vector<SubTool>{};
    const std::size_t beforeActive = m_activeSubToolIndex;

    if (!active.layers.empty()) {
        active.evaluateLayers();
        active.layers.clear();
        active.layerBaseVertices.clear();
        active.activeLayerIndex.reset();
    }

    Mesh decimated = decimateMesh(active.mesh, targetRatio);
    if (decimated.empty()) {
        return false;
    }

    active.subdivLevels.clear();
    active.activeSubdivLevel = 0;
    active.mesh = std::move(decimated);
    ++active.topologyRevision;
    ++active.geometryRevision;
    ++m_sceneRevision;

    if (recordUndo) {
        m_history.pushAction(SubToolSnapshotAction{
            std::move(before), beforeActive, m_subTools, m_activeSubToolIndex});
    }
    return true;
}

bool Document::unwrapActiveSubToolUvs(bool recordUndo) {
    if (m_subTools.empty()) {
        return false;
    }
    SubTool& active = activeSubTool();
    if (active.mesh.empty()) {
        return false;
    }

    std::vector<SubTool> before = recordUndo ? m_subTools : std::vector<SubTool>{};
    const std::size_t beforeActive = m_activeSubToolIndex;

    if (!active.layers.empty()) {
        active.evaluateLayers();
        active.layers.clear();
        active.layerBaseVertices.clear();
        active.activeLayerIndex.reset();
    }

    Mesh unwrapped = unwrapMeshBoxAtlas(active.mesh);
    if (unwrapped.empty()) {
        return false;
    }

    active.subdivLevels.clear();
    active.activeSubdivLevel = 0;
    active.mesh = std::move(unwrapped);
    ++active.topologyRevision;
    ++active.geometryRevision;
    ++m_sceneRevision;

    if (recordUndo) {
        m_history.pushAction(SubToolSnapshotAction{
            std::move(before), beforeActive, m_subTools, m_activeSubToolIndex});
    }
    return true;
}

std::uint64_t Document::addLayer(std::string name, bool recordUndo) {
    if (m_subTools.empty()) {
        return 0;
    }
    SubTool& active = activeSubTool();
    std::vector<SubTool> before = recordUndo ? m_subTools : std::vector<SubTool>{};
    const std::size_t beforeActive = m_activeSubToolIndex;

    if (active.layers.empty()) {
        active.layerBaseVertices = active.mesh.vertices;
    }

    SculptLayer layer;
    layer.id = active.nextLayerId++;
    layer.name = name.empty() ? ("Layer " + std::to_string(active.layers.size() + 1)) : std::move(name);
    layer.visible = true;
    layer.intensity = 1.0f;
    active.layers.push_back(std::move(layer));
    active.activeLayerIndex = active.layers.size() - 1;
    ++m_sceneRevision;

    if (recordUndo) {
        m_history.pushAction(SubToolSnapshotAction{
            std::move(before), beforeActive, m_subTools, m_activeSubToolIndex});
    }
    return active.layers.back().id;
}

bool Document::deleteActiveLayer(bool recordUndo) {
    if (m_subTools.empty()) {
        return false;
    }
    SubTool& active = activeSubTool();
    if (!active.activeLayerIndex.has_value() || *active.activeLayerIndex >= active.layers.size()) {
        return false;
    }

    std::vector<SubTool> before = recordUndo ? m_subTools : std::vector<SubTool>{};
    const std::size_t beforeActive = m_activeSubToolIndex;

    active.layers.erase(active.layers.begin() + static_cast<std::ptrdiff_t>(*active.activeLayerIndex));
    if (active.layers.empty()) {
        if (active.layerBaseVertices.size() == active.mesh.vertices.size()) {
            active.mesh.vertices = active.layerBaseVertices;
            recomputeBounds(active.mesh);
            recomputeNormals(active.mesh);
        }
        active.layerBaseVertices.clear();
        active.activeLayerIndex.reset();
        ++active.geometryRevision;
    } else {
        if (*active.activeLayerIndex >= active.layers.size()) {
            active.activeLayerIndex = active.layers.size() - 1;
        }
        active.evaluateLayers();
    }
    ++m_sceneRevision;

    if (recordUndo) {
        m_history.pushAction(SubToolSnapshotAction{
            std::move(before), beforeActive, m_subTools, m_activeSubToolIndex});
    }
    return true;
}

bool Document::setActiveLayer(std::optional<std::size_t> index) noexcept {
    if (m_subTools.empty()) {
        return false;
    }
    SubTool& active = activeSubTool();
    if (index.has_value() && *index >= active.layers.size()) {
        return false;
    }
    active.activeLayerIndex = index;
    return true;
}

bool Document::setLayerVisible(std::size_t index, bool visible) {
    if (m_subTools.empty()) {
        return false;
    }
    SubTool& active = activeSubTool();
    if (index >= active.layers.size() || active.layers[index].visible == visible) {
        return false;
    }
    active.layers[index].visible = visible;
    active.evaluateLayers();
    ++m_sceneRevision;
    return true;
}

bool Document::setLayerIntensity(std::size_t index, float intensity) {
    if (m_subTools.empty() || !std::isfinite(intensity)) {
        return false;
    }
    SubTool& active = activeSubTool();
    if (index >= active.layers.size()) {
        return false;
    }
    const float clamped = std::clamp(intensity, -1.0f, 2.0f);
    if (std::abs(active.layers[index].intensity - clamped) < 1e-5f) {
        return false;
    }
    active.layers[index].intensity = clamped;
    active.evaluateLayers();
    ++m_sceneRevision;
    return true;
}

bool Document::bakeAllLayers(bool recordUndo) {
    if (m_subTools.empty()) {
        return false;
    }
    SubTool& active = activeSubTool();
    if (active.layers.empty()) {
        return false;
    }

    std::vector<SubTool> before = recordUndo ? m_subTools : std::vector<SubTool>{};
    const std::size_t beforeActive = m_activeSubToolIndex;

    active.evaluateLayers();
    active.layers.clear();
    active.layerBaseVertices.clear();
    active.activeLayerIndex.reset();
    ++active.geometryRevision;
    ++m_sceneRevision;

    if (recordUndo) {
        m_history.pushAction(SubToolSnapshotAction{
            std::move(before), beforeActive, m_subTools, m_activeSubToolIndex});
    }
    return true;
}

bool Document::clearActiveMask(bool recordUndo) {
    if (m_subTools.empty()) {
        return false;
    }
    SubTool& active = activeSubTool();
    ensureAttributes(active.mesh);
    std::vector<MaskDelta> deltas;
    for (std::size_t i = 0; i < active.mesh.masks.size(); ++i) {
        if (active.mesh.masks[i] != 0.0f) {
            deltas.push_back(MaskDelta{static_cast<std::uint32_t>(i), active.mesh.masks[i], 0.0f});
            active.mesh.masks[i] = 0.0f;
        }
    }
    if (deltas.empty()) {
        return false;
    }
    ++active.geometryRevision;
    ++m_sceneRevision;
    if (recordUndo) {
        m_history.pushAction(MaskEditAction{active.id, std::move(deltas)});
    }
    return true;
}

bool Document::invertActiveMask(bool recordUndo) {
    if (m_subTools.empty()) {
        return false;
    }
    SubTool& active = activeSubTool();
    ensureAttributes(active.mesh);
    std::vector<MaskDelta> deltas;
    deltas.reserve(active.mesh.masks.size());
    for (std::size_t i = 0; i < active.mesh.masks.size(); ++i) {
        const float before = active.mesh.masks[i];
        const float after = std::clamp(1.0f - before, 0.0f, 1.0f);
        if (after != before) {
            deltas.push_back(MaskDelta{static_cast<std::uint32_t>(i), before, after});
            active.mesh.masks[i] = after;
        }
    }
    if (deltas.empty()) {
        return false;
    }
    ++active.geometryRevision;
    ++m_sceneRevision;
    if (recordUndo) {
        m_history.pushAction(MaskEditAction{active.id, std::move(deltas)});
    }
    return true;
}

bool Document::blurActiveMask(bool recordUndo) {
    if (m_subTools.empty()) {
        return false;
    }
    SubTool& active = activeSubTool();
    ensureAttributes(active.mesh);
    const std::vector<float> snapshot = active.mesh.masks;
    std::vector<MaskDelta> deltas;
    for (std::size_t i = 0; i < snapshot.size(); ++i) {
        if (i >= active.mesh.adjacency.size() || active.mesh.adjacency[i].empty()) {
            continue;
        }
        float sum = snapshot[i];
        std::size_t count = 1;
        for (const std::uint32_t nb : active.mesh.adjacency[i]) {
            if (nb < snapshot.size()) {
                sum += snapshot[nb];
                ++count;
            }
        }
        const float avg = std::clamp(sum / static_cast<float>(count), 0.0f, 1.0f);
        if (std::abs(avg - snapshot[i]) > 1e-6f) {
            deltas.push_back(MaskDelta{static_cast<std::uint32_t>(i), snapshot[i], avg});
            active.mesh.masks[i] = avg;
        }
    }
    if (deltas.empty()) {
        return false;
    }
    ++active.geometryRevision;
    ++m_sceneRevision;
    if (recordUndo) {
        m_history.pushAction(MaskEditAction{active.id, std::move(deltas)});
    }
    return true;
}

bool Document::storeMorphTarget() {
    if (m_subTools.empty() || activeSubTool().mesh.empty()) {
        return false;
    }
    activeSubTool().morphTargetVertices = activeSubTool().mesh.vertices;
    return true;
}

bool Document::switchMorphTarget(bool recordUndo) {
    if (m_subTools.empty()) {
        return false;
    }
    SubTool& active = activeSubTool();
    if (active.morphTargetVertices.size() != active.mesh.vertices.size()) {
        return false;
    }

    std::vector<VertexDelta> deltas;
    deltas.reserve(active.mesh.vertices.size());
    for (std::size_t i = 0; i < active.mesh.vertices.size(); ++i) {
        const Vec3 before = active.mesh.vertices[i];
        const Vec3 after = active.morphTargetVertices[i];
        if (before != after && isFinite(after)) {
            deltas.push_back(VertexDelta{static_cast<std::uint32_t>(i), before, after});
            active.mesh.vertices[i] = after;
            active.morphTargetVertices[i] = before;
        }
    }
    if (deltas.empty()) {
        return false;
    }
    recomputeBounds(active.mesh);
    recomputeNormals(active.mesh);
    ++active.geometryRevision;
    ++m_sceneRevision;
    if (recordUndo) {
        m_history.push(std::move(deltas), active.id);
    }
    return true;
}

bool Document::saveSelectionSet(std::string name, bool recordUndo) {
    if (m_subTools.empty()) {
        return false;
    }
    SubTool& active = activeSubTool();
    if (active.selectionSets.size() >= 128u) {
        return false;
    }
    std::vector<SubTool> before = recordUndo ? m_subTools : std::vector<SubTool>{};
    const std::size_t beforeActive = m_activeSubToolIndex;
    ensureAttributes(active.mesh);
    SelectionSet set;
    set.name = name.empty() ? ("Set " + std::to_string(active.selectionSets.size() + 1)) : std::move(name);
    set.topologySignature = meshTopologySignature(active.mesh);
    set.vertexCount = static_cast<std::uint32_t>(active.mesh.vertices.size());
    set.indexCount = static_cast<std::uint32_t>(active.mesh.indices.size());
    set.subdivisionLevel = static_cast<std::uint32_t>(active.activeSubdivLevel);
    set.fullState = true;
    set.masks = active.mesh.masks;
    set.colors = active.mesh.colors;
    set.uvs = active.mesh.uvs;
    set.polygroups = active.mesh.polygroups;
    if (active.morphTargetVertices.size() == active.mesh.vertices.size()) {
        set.morphVertices = active.morphTargetVertices;
    }
    active.selectionSets.push_back(std::move(set));
    ++m_sceneRevision;
    if (recordUndo) {
        m_history.pushAction(SubToolSnapshotAction{
            std::move(before), beforeActive, m_subTools, m_activeSubToolIndex});
    }
    return true;
}

bool Document::applySelectionSet(std::size_t index, bool recordUndo) {
    if (m_subTools.empty()) {
        return false;
    }
    SubTool& active = activeSubTool();
    if (index >= active.selectionSets.size()) {
        return false;
    }
    const SelectionSet& set = active.selectionSets[index];
    Mesh* targetMesh = &active.mesh;
    if (set.fullState) {
        if (set.subdivisionLevel >= active.subdivisionCount()) {
            return false;
        }
        if (!active.subdivLevels.empty() && set.subdivisionLevel != active.activeSubdivLevel) {
            targetMesh = &active.subdivLevels[set.subdivisionLevel].mesh;
        }
    }
    if (set.masks.size() != targetMesh->vertices.size()) {
        return false;
    }
    if (set.fullState) {
        if (set.vertexCount != targetMesh->vertices.size() ||
            set.indexCount != targetMesh->indices.size() ||
            set.topologySignature == 0 ||
            meshTopologySignature(*targetMesh) != set.topologySignature ||
            set.colors.size() != targetMesh->vertices.size() ||
            (!set.uvs.empty() && set.uvs.size() != targetMesh->vertices.size()) ||
            set.polygroups.size() != targetMesh->triangleCount() ||
            (!set.morphVertices.empty() && set.morphVertices.size() != targetMesh->vertices.size())) {
            return false;
        }
        for (const float mask : set.masks) {
            if (!std::isfinite(mask) || mask < 0.0f || mask > 1.0f) return false;
        }
        for (const Vec3& color : set.colors) {
            if (!isFinite(color)) return false;
        }
        for (const Vec2& uv : set.uvs) {
            if (!std::isfinite(uv.u) || !std::isfinite(uv.v)) return false;
        }
        for (const Vec3& morph : set.morphVertices) {
            if (!isFinite(morph)) return false;
        }
    }

    std::vector<SubTool> before = recordUndo ? m_subTools : std::vector<SubTool>{};
    const std::size_t beforeActive = m_activeSubToolIndex;
    if (set.fullState) {
        if (!active.subdivLevels.empty() && set.subdivisionLevel != active.activeSubdivLevel) {
            active.activeSubdivLevel = set.subdivisionLevel;
            active.mesh = *targetMesh;
            targetMesh = &active.mesh;
        }
        targetMesh->masks = set.masks;
        targetMesh->colors = set.colors;
        targetMesh->uvs = set.uvs;
        targetMesh->polygroups = set.polygroups;
        active.morphTargetVertices = set.morphVertices;
    } else {
        ensureAttributes(*targetMesh);
        for (std::size_t i = 0; i < set.masks.size(); ++i) {
            if (!std::isfinite(set.masks[i]) || set.masks[i] < 0.0f || set.masks[i] > 1.0f) {
                return false;
            }
        }
        targetMesh->masks = set.masks;
    }
    if (!active.subdivLevels.empty() && active.activeSubdivLevel < active.subdivLevels.size()) {
        active.subdivLevels[active.activeSubdivLevel].mesh = active.mesh;
    }
    ++active.geometryRevision;
    if (set.fullState && (active.subdivLevels.empty() || active.activeSubdivLevel < active.subdivLevels.size())) {
        ++active.topologyRevision;
    }
    ++m_sceneRevision;
    if (recordUndo) {
        m_history.pushAction(SubToolSnapshotAction{
            std::move(before), beforeActive, m_subTools, m_activeSubToolIndex});
    }
    return true;
}

std::uint16_t Document::groupFromActiveMask() {
    if (m_subTools.empty()) {
        return 0;
    }
    SubTool& active = activeSubTool();
    const std::uint16_t gid = active.nextPolygroupId++;
    if (assignPolygroupFromMask(active.mesh, gid) == 0) {
        return 0;
    }
    return gid;
}

bool Document::isolatePolygroupToMask(std::uint16_t groupId, bool recordUndo) {
    if (m_subTools.empty()) {
        return false;
    }
    SubTool& active = activeSubTool();
    ensureAttributes(active.mesh);
    const std::size_t vCount = active.mesh.vertices.size();
    std::vector<float> nextMasks(vCount, 1.0f);

    const std::size_t triCount = active.mesh.triangleCount();
    for (std::size_t t = 0; t < triCount; ++t) {
        if (active.mesh.polygroups[t] == groupId) {
            for (int k = 0; k < 3; ++k) {
                const std::uint32_t vi = active.mesh.indices[t * 3 + k];
                if (vi < vCount) {
                    nextMasks[vi] = 0.0f;
                }
            }
        }
    }

    std::vector<MaskDelta> deltas;
    for (std::size_t i = 0; i < vCount; ++i) {
        if (active.mesh.masks[i] != nextMasks[i]) {
            deltas.push_back(MaskDelta{static_cast<std::uint32_t>(i), active.mesh.masks[i], nextMasks[i]});
            active.mesh.masks[i] = nextMasks[i];
        }
    }
    if (deltas.empty()) {
        return false;
    }
    ++active.geometryRevision;
    ++m_sceneRevision;
    if (recordUndo) {
        m_history.pushAction(MaskEditAction{active.id, std::move(deltas)});
    }
    return true;
}

Aabb Document::sceneBounds() const noexcept {
    Aabb total;
    for (const SubTool& st : m_subTools) {
        if (!st.visible || st.mesh.empty()) {
            continue;
        }
        const Aabb wb = st.worldBounds();
        if (wb.valid) {
            total.expand(wb.min);
            total.expand(wb.max);
        }
    }
    if (!total.valid && !m_subTools.empty()) {
        return activeSubTool().worldBounds();
    }
    return total;
}

void Document::replaceMesh(Mesh mesh, std::string name) {
    rebuildDerivedData(mesh);
    m_subTools.clear();
    SubTool st;
    st.id = m_nextSubToolId++;
    st.name = name;
    st.mesh = std::move(mesh);
    m_subTools.push_back(std::move(st));
    m_activeSubToolIndex = 0;
    m_name = std::move(name);
    m_history.clear();
    ++m_sceneRevision;
}

void Document::replaceSubTools(std::vector<SubTool> subTools, std::size_t activeIndex, std::string docName) {
    if (subTools.empty()) {
        replaceMesh(makeSubdividedSphere(1.0f, 16), std::move(docName));
        return;
    }
    std::uint64_t maxId = 0;
    for (SubTool& st : subTools) {
        rebuildDerivedData(st.mesh);
        if (st.id == 0) {
            st.id = ++maxId;
        } else {
            maxId = std::max(maxId, st.id);
        }
    }
    m_subTools = std::move(subTools);
    m_activeSubToolIndex = std::min(activeIndex, m_subTools.size() - 1);
    m_nextSubToolId = maxId + 1;
    m_name = std::move(docName);
    m_history.clear();
    ++m_sceneRevision;
}

bool Document::applyVertexDeltas(std::span<const VertexDelta> deltas,
                                 bool forward,
                                 std::uint64_t subToolId) {
    SubTool* targetSt = (subToolId == 0) ? &activeSubTool() : findSubToolById(subToolId);
    if (!targetSt) {
        return false;
    }

    Mesh& mesh = targetSt->mesh;
    const std::size_t vCount = mesh.vertices.size();
    for (const VertexDelta& d : deltas) {
        if (d.index >= vCount) {
            return false;
        }
        const Vec3& target = forward ? d.after : d.before;
        if (!isFinite(target)) {
            return false;
        }
    }

    SculptLayer* activeLayer = nullptr;
    if (targetSt->activeLayerIndex.has_value() &&
        *targetSt->activeLayerIndex < targetSt->layers.size() &&
        targetSt->layerBaseVertices.size() == vCount) {
        SculptLayer& candidate = targetSt->layers[*targetSt->activeLayerIndex];
        if (candidate.visible && std::abs(candidate.intensity) > 1e-4f) {
            activeLayer = &candidate;
        }
    }

    for (const VertexDelta& d : deltas) {
        const Vec3 prev = mesh.vertices[d.index];
        const Vec3 next = forward ? d.after : d.before;
        mesh.vertices[d.index] = next;
        if (activeLayer) {
            const Vec3 diff = (next - prev) / activeLayer->intensity;
            Vec3& stored = activeLayer->positionOffsets[d.index];
            stored += diff;
            if (lengthSq(stored) < 1e-12f) {
                activeLayer->positionOffsets.erase(d.index);
            }
        }
    }

    recomputeBounds(mesh);
    recomputeNormals(mesh);
    ++targetSt->geometryRevision;
    ++m_sceneRevision;
    return true;
}

bool Document::applyMaskDeltas(std::span<const MaskDelta> deltas,
                               bool forward,
                               std::uint64_t subToolId) {
    SubTool* targetSt = (subToolId == 0) ? &activeSubTool() : findSubToolById(subToolId);
    if (!targetSt) {
        return false;
    }
    ensureAttributes(targetSt->mesh);
    const std::size_t vCount = targetSt->mesh.masks.size();
    for (const MaskDelta& d : deltas) {
        const float val = forward ? d.after : d.before;
        if (d.index >= vCount || !std::isfinite(val)) {
            return false;
        }
    }
    for (const MaskDelta& d : deltas) {
        targetSt->mesh.masks[d.index] = std::clamp(forward ? d.after : d.before, 0.0f, 1.0f);
    }
    ++targetSt->geometryRevision;
    ++m_sceneRevision;
    return true;
}

bool Document::applyColorDeltas(std::span<const ColorDelta> deltas,
                                bool forward,
                                std::uint64_t subToolId) {
    SubTool* targetSt = (subToolId == 0) ? &activeSubTool() : findSubToolById(subToolId);
    if (!targetSt) {
        return false;
    }
    ensureAttributes(targetSt->mesh);
    const std::size_t vCount = targetSt->mesh.colors.size();
    for (const ColorDelta& d : deltas) {
        const Vec3& val = forward ? d.after : d.before;
        if (d.index >= vCount || !isFinite(val)) {
            return false;
        }
    }
    for (const ColorDelta& d : deltas) {
        const Vec3& val = forward ? d.after : d.before;
        targetSt->mesh.colors[d.index] = Vec3{
            std::clamp(val.x, 0.0f, 1.0f),
            std::clamp(val.y, 0.0f, 1.0f),
            std::clamp(val.z, 0.0f, 1.0f),
        };
    }
    ++targetSt->geometryRevision;
    ++m_sceneRevision;
    return true;
}

bool Document::applyUndoAction(const UndoAction& action, bool forward) {
    if (const auto* vEdit = std::get_if<VertexEditAction>(&action)) {
        return applyVertexDeltas(vEdit->deltas, forward, vEdit->subToolId);
    }
    if (const auto* mEdit = std::get_if<MaskEditAction>(&action)) {
        return applyMaskDeltas(mEdit->deltas, forward, mEdit->subToolId);
    }
    if (const auto* cEdit = std::get_if<ColorEditAction>(&action)) {
        return applyColorDeltas(cEdit->deltas, forward, cEdit->subToolId);
    }
    if (const auto* tEdit = std::get_if<TransformEditAction>(&action)) {
        SubTool* st = findSubToolById(tEdit->subToolId);
        if (!st) {
            return false;
        }
        const Transform& target = forward ? tEdit->after : tEdit->before;
        if (!target.isFinite()) {
            return false;
        }
        st->transform = target;
        ++m_sceneRevision;
        return true;
    }
    if (const auto* sEdit = std::get_if<SubToolSnapshotAction>(&action)) {
        const auto& targetList = forward ? sEdit->afterSubTools : sEdit->beforeSubTools;
        const std::size_t targetActive = forward ? sEdit->afterActive : sEdit->beforeActive;
        if (targetList.empty()) {
            return false;
        }
        m_subTools = targetList;
        m_activeSubToolIndex = std::min(targetActive, m_subTools.size() - 1);
        for (SubTool& st : m_subTools) {
            ++st.topologyRevision;
            ++st.geometryRevision;
        }
        ++m_sceneRevision;
        return true;
    }
    return false;
}

}  // namespace sculptforge
