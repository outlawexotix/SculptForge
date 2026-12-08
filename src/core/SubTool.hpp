#pragma once

#include "core/Mesh.hpp"
#include "core/SculptLayer.hpp"
#include "core/SelectionSets.hpp"
#include "core/Transform.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace sculptforge {

struct SubdivisionLevel {
    Mesh mesh;
    // Empty for level 0; for level k > 0, parent coarse vertex pairs for each edge vertex.
    std::vector<std::pair<std::uint32_t, std::uint32_t>> edgeParents;
};

struct SubTool {
    std::uint64_t id = 1;
    std::string name = "Sphere";
    bool visible = true;
    Transform transform{};
    Mesh mesh;
    std::vector<SubdivisionLevel> subdivLevels;
    std::size_t activeSubdivLevel = 0;

    // Non-destructive sculpt layers (active on current mesh resolution).
    std::vector<Vec3> layerBaseVertices;
    std::vector<SculptLayer> layers;
    std::optional<std::size_t> activeLayerIndex;
    std::uint64_t nextLayerId = 1;

    // ZBrush 2027 parity: Morph Target & named Selection Sets
    std::vector<Vec3> morphTargetVertices;
    std::vector<SelectionSet> selectionSets;
    std::uint16_t nextPolygroupId = 1;

    std::uint64_t geometryRevision = 1;
    std::uint64_t topologyRevision = 1;

    [[nodiscard]] std::size_t subdivisionCount() const noexcept {
        return subdivLevels.empty() ? 1u : subdivLevels.size();
    }

    [[nodiscard]] Aabb worldBounds() const noexcept {
        return transform.transformBounds(mesh.bounds);
    }

    void evaluateLayers();
};

}  // namespace sculptforge
