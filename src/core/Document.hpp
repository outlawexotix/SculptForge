#pragma once

#include "core/Mesh.hpp"
#include "core/SubTool.hpp"
#include "core/UndoHistory.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace sculptforge {

class Document {
public:
    Document();
    Document(Mesh mesh, std::string name);

    // Convenience accessors for the active subtool
    [[nodiscard]] const Mesh& mesh() const noexcept { return activeSubTool().mesh; }
    [[nodiscard]] Mesh& mesh() noexcept { return activeSubTool().mesh; }

    [[nodiscard]] const std::string& name() const noexcept { return m_name; }
    void setName(std::string name) { m_name = std::move(name); }

    [[nodiscard]] const std::vector<SubTool>& subTools() const noexcept { return m_subTools; }
    [[nodiscard]] std::vector<SubTool>& subTools() noexcept { return m_subTools; }
    [[nodiscard]] std::size_t activeSubToolIndex() const noexcept { return m_activeSubToolIndex; }
    [[nodiscard]] const SubTool& activeSubTool() const noexcept { return m_subTools[m_activeSubToolIndex]; }
    [[nodiscard]] SubTool& activeSubTool() noexcept { return m_subTools[m_activeSubToolIndex]; }
    [[nodiscard]] SubTool* findSubToolById(std::uint64_t id) noexcept;
    [[nodiscard]] const SubTool* findSubToolById(std::uint64_t id) const noexcept;

    bool setActiveSubTool(std::size_t index) noexcept;
    bool setSubToolVisible(std::size_t index, bool visible) noexcept;
    std::uint64_t addSubTool(Mesh mesh, std::string name, bool recordUndo = true,
                             const Transform& initialTransform = {});
    bool duplicateActiveSubTool(bool recordUndo = true);
    bool removeActiveSubTool(bool recordUndo = true);
    bool setActiveSubToolTransform(const Transform& transform, bool recordUndo = true);
    bool subdivideActiveSubTool(bool recordUndo = true);
    bool setActiveSubdivisionLevel(std::size_t targetLevel);
    bool remeshActiveSubTool(std::uint32_t resolution, bool recordUndo = true);
    bool decimateActiveSubTool(float targetRatio, bool recordUndo = true);
    bool unwrapActiveSubToolUvs(bool recordUndo = true);
    std::uint64_t addLayer(std::string name, bool recordUndo = true);
    bool deleteActiveLayer(bool recordUndo = true);
    bool setActiveLayer(std::optional<std::size_t> index) noexcept;
    bool setLayerVisible(std::size_t index, bool visible);
    bool setLayerIntensity(std::size_t index, float intensity);
    bool bakeAllLayers(bool recordUndo = true);
    bool clearActiveMask(bool recordUndo = true);
    bool invertActiveMask(bool recordUndo = true);
    bool blurActiveMask(bool recordUndo = true);
    bool storeMorphTarget();
    bool switchMorphTarget(bool recordUndo = true);
    bool saveSelectionSet(std::string name, bool recordUndo = true);
    bool applySelectionSet(std::size_t index, bool recordUndo = true);
    std::uint16_t groupFromActiveMask();
    bool isolatePolygroupToMask(std::uint16_t groupId, bool recordUndo = true);

    [[nodiscard]] Aabb sceneBounds() const noexcept;

    [[nodiscard]] UndoHistory& history() noexcept { return m_history; }
    [[nodiscard]] const UndoHistory& history() const noexcept { return m_history; }

    [[nodiscard]] bool isDirty() const noexcept { return m_history.isDirty(); }
    void markSaved() noexcept { m_history.markSaved(); }

    [[nodiscard]] std::uint64_t geometryRevision() const noexcept { return activeSubTool().geometryRevision; }
    [[nodiscard]] std::uint64_t topologyRevision() const noexcept { return activeSubTool().topologyRevision; }
    [[nodiscard]] std::uint64_t sceneRevision() const noexcept { return m_sceneRevision; }
    void notifyGeometryChanged() noexcept {
        ++activeSubTool().geometryRevision;
        ++m_sceneRevision;
    }

    void replaceMesh(Mesh mesh, std::string name);
    void replaceSubTools(std::vector<SubTool> subTools, std::size_t activeIndex, std::string docName);
    bool applyVertexDeltas(std::span<const VertexDelta> deltas, bool forward, std::uint64_t subToolId = 0);
    bool applyMaskDeltas(std::span<const MaskDelta> deltas, bool forward, std::uint64_t subToolId = 0);
    bool applyColorDeltas(std::span<const ColorDelta> deltas, bool forward, std::uint64_t subToolId = 0);
    bool applyUndoAction(const UndoAction& action, bool forward);

private:
    std::vector<SubTool> m_subTools;
    std::size_t m_activeSubToolIndex = 0;
    std::uint64_t m_nextSubToolId = 2;
    std::string m_name = "Sphere";
    UndoHistory m_history;
    std::uint64_t m_sceneRevision = 1;
};

}  // namespace sculptforge
