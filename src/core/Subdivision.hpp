#pragma once

#include "core/Mesh.hpp"

#include <cstdint>
#include <utility>
#include <vector>

namespace sculptforge {

struct SubdivisionResult {
    Mesh fineMesh;
    // For each edge vertex (at index coarseVertexCount + e), stores its two coarse parent vertex indices.
    std::vector<std::pair<std::uint32_t, std::uint32_t>> edgeParents;
};

// Performs watertight Loop triangle subdivision preserving X-symmetry, colors, and masks.
SubdivisionResult subdivideMesh(const Mesh& coarseMesh);

// Propagates coarse vertex displacements up to a fine level while preserving fine detail.
void propagateCoarseToFine(const Mesh& prevCoarse,
                           const Mesh& newCoarse,
                           const std::vector<std::pair<std::uint32_t, std::uint32_t>>& edgeParents,
                           Mesh& fineMesh);

// Projects fine-level vertex positions/attributes back down to the corresponding coarse level.
void projectFineToCoarse(const Mesh& fineMesh, Mesh& coarseMesh);

}  // namespace sculptforge
