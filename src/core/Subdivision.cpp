#include "core/Subdivision.hpp"

#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace sculptforge {

namespace {

constexpr float kSeamEpsilon = 1e-5f;

std::uint64_t makeEdgeKey(std::uint32_t a, std::uint32_t b) noexcept {
    const std::uint32_t lo = std::min(a, b);
    const std::uint32_t hi = std::max(a, b);
    return (static_cast<std::uint64_t>(lo) << 32u) | static_cast<std::uint64_t>(hi);
}

struct EdgeInfo {
    std::uint32_t v0 = 0;
    std::uint32_t v1 = 0;
    std::uint32_t oppCount = 0;
    std::uint32_t opp[2] = {0, 0};
    std::uint32_t fineIndex = 0;
};

}  // namespace

SubdivisionResult subdivideMesh(const Mesh& coarseMesh) {
    SubdivisionResult result;
    if (coarseMesh.empty()) {
        return result;
    }

    const std::size_t vCount = coarseMesh.vertices.size();
    const std::size_t triCount = coarseMesh.triangleCount();

    std::unordered_map<std::uint64_t, EdgeInfo> edges;
    edges.reserve(triCount * 3 / 2 + 8);
    std::vector<std::uint64_t> edgeOrder;
    edgeOrder.reserve(triCount * 3 / 2 + 8);

    auto registerEdge = [&](std::uint32_t a, std::uint32_t b, std::uint32_t opp) {
        const std::uint64_t key = makeEdgeKey(a, b);
        auto it = edges.find(key);
        if (it == edges.end()) {
            EdgeInfo info;
            info.v0 = std::min(a, b);
            info.v1 = std::max(a, b);
            info.opp[0] = opp;
            info.oppCount = 1;
            edges.emplace(key, info);
            edgeOrder.push_back(key);
        } else if (it->second.oppCount < 2) {
            it->second.opp[it->second.oppCount++] = opp;
        }
    };

    for (std::size_t t = 0; t < triCount; ++t) {
        const std::uint32_t i0 = coarseMesh.indices[t * 3 + 0];
        const std::uint32_t i1 = coarseMesh.indices[t * 3 + 1];
        const std::uint32_t i2 = coarseMesh.indices[t * 3 + 2];
        if (i0 >= vCount || i1 >= vCount || i2 >= vCount) {
            continue;
        }
        registerEdge(i0, i1, i2);
        registerEdge(i1, i2, i0);
        registerEdge(i2, i0, i1);
    }

    // Track boundary neighbors per vertex for Loop boundary smoothing rule.
    std::vector<std::vector<std::uint32_t>> boundaryNeighbors(vCount);
    for (const std::uint64_t key : edgeOrder) {
        const EdgeInfo& e = edges[key];
        if (e.oppCount == 1) {
            boundaryNeighbors[e.v0].push_back(e.v1);
            boundaryNeighbors[e.v1].push_back(e.v0);
        }
    }

    Mesh& fine = result.fineMesh;
    const std::size_t totalFineVerts = vCount + edgeOrder.size();
    fine.vertices.resize(totalFineVerts);
    fine.colors.resize(totalFineVerts, Mesh::kDefaultClayColor);
    fine.masks.resize(totalFineVerts, 0.0f);

    // 1. Even (original) vertices via Loop weights.
    for (std::size_t i = 0; i < vCount; ++i) {
        const Vec3& v = coarseMesh.vertices[i];
        Vec3 smoothed = v;

        if (boundaryNeighbors[i].size() == 2) {
            const Vec3& b0 = coarseMesh.vertices[boundaryNeighbors[i][0]];
            const Vec3& b1 = coarseMesh.vertices[boundaryNeighbors[i][1]];
            smoothed = v * 0.75f + (b0 + b1) * 0.125f;
        } else if (i < coarseMesh.adjacency.size() && !coarseMesh.adjacency[i].empty()) {
            const auto& adj = coarseMesh.adjacency[i];
            const std::size_t n = adj.size();
            const float beta = (n == 3) ? (3.0f / 16.0f) : (3.0f / (8.0f * static_cast<float>(n)));
            Vec3 nbSum{};
            for (const std::uint32_t nb : adj) {
                if (nb < vCount) {
                    nbSum += coarseMesh.vertices[nb];
                }
            }
            smoothed = v * (1.0f - static_cast<float>(n) * beta) + nbSum * beta;
        }

        if (std::abs(v.x) <= kSeamEpsilon) {
            smoothed.x = 0.0f;
        }
        fine.vertices[i] = smoothed;
        if (i < coarseMesh.colors.size()) {
            fine.colors[i] = coarseMesh.colors[i];
        }
        if (i < coarseMesh.masks.size()) {
            fine.masks[i] = coarseMesh.masks[i];
        }
    }

    // 2. Odd (edge-midpoint) vertices via Loop weights.
    result.edgeParents.reserve(edgeOrder.size());
    for (std::size_t eIdx = 0; eIdx < edgeOrder.size(); ++eIdx) {
        EdgeInfo& e = edges[edgeOrder[eIdx]];
        const auto fineIdx = static_cast<std::uint32_t>(vCount + eIdx);
        e.fineIndex = fineIdx;
        result.edgeParents.emplace_back(e.v0, e.v1);

        const Vec3& p0 = coarseMesh.vertices[e.v0];
        const Vec3& p1 = coarseMesh.vertices[e.v1];
        Vec3 pos = (p0 + p1) * 0.5f;
        if (e.oppCount == 2) {
            const Vec3& o0 = coarseMesh.vertices[e.opp[0]];
            const Vec3& o1 = coarseMesh.vertices[e.opp[1]];
            pos = (p0 + p1) * 0.375f + (o0 + o1) * 0.125f;
        }
        if (std::abs(p0.x + p1.x) <= kSeamEpsilon && std::abs(p0.x) <= kSeamEpsilon) {
            pos.x = 0.0f;
        }
        fine.vertices[fineIdx] = pos;

        if (e.v0 < coarseMesh.colors.size() && e.v1 < coarseMesh.colors.size()) {
            fine.colors[fineIdx] = (coarseMesh.colors[e.v0] + coarseMesh.colors[e.v1]) * 0.5f;
        }
        if (e.v0 < coarseMesh.masks.size() && e.v1 < coarseMesh.masks.size()) {
            fine.masks[fineIdx] = (coarseMesh.masks[e.v0] + coarseMesh.masks[e.v1]) * 0.5f;
        }
    }

    // 3. Split each coarse triangle into 4 watertight fine triangles.
    fine.indices.reserve(triCount * 12u);
    for (std::size_t t = 0; t < triCount; ++t) {
        const std::uint32_t i0 = coarseMesh.indices[t * 3 + 0];
        const std::uint32_t i1 = coarseMesh.indices[t * 3 + 1];
        const std::uint32_t i2 = coarseMesh.indices[t * 3 + 2];
        if (i0 >= vCount || i1 >= vCount || i2 >= vCount) {
            continue;
        }
        const std::uint32_t e01 = edges[makeEdgeKey(i0, i1)].fineIndex;
        const std::uint32_t e12 = edges[makeEdgeKey(i1, i2)].fineIndex;
        const std::uint32_t e20 = edges[makeEdgeKey(i2, i0)].fineIndex;

        fine.indices.push_back(i0);
        fine.indices.push_back(e01);
        fine.indices.push_back(e20);

        fine.indices.push_back(e01);
        fine.indices.push_back(i1);
        fine.indices.push_back(e12);

        fine.indices.push_back(e20);
        fine.indices.push_back(e12);
        fine.indices.push_back(i2);

        fine.indices.push_back(e01);
        fine.indices.push_back(e12);
        fine.indices.push_back(e20);
    }

    rebuildDerivedData(fine);
    return result;
}

void propagateCoarseToFine(const Mesh& prevCoarse,
                           const Mesh& newCoarse,
                           const std::vector<std::pair<std::uint32_t, std::uint32_t>>& edgeParents,
                           Mesh& fineMesh) {
    const std::size_t coarseCount = prevCoarse.vertices.size();
    if (coarseCount == 0 || newCoarse.vertices.size() != coarseCount ||
        fineMesh.vertices.size() != coarseCount + edgeParents.size()) {
        return;
    }

    ensureAttributes(fineMesh);
    for (std::size_t i = 0; i < coarseCount; ++i) {
        const Vec3 delta = newCoarse.vertices[i] - prevCoarse.vertices[i];
        if (isFinite(delta)) {
            fineMesh.vertices[i] += delta;
        }
        if (i < newCoarse.colors.size()) {
            fineMesh.colors[i] = newCoarse.colors[i];
        }
        if (i < newCoarse.masks.size()) {
            fineMesh.masks[i] = newCoarse.masks[i];
        }
    }

    for (std::size_t e = 0; e < edgeParents.size(); ++e) {
        const auto [a, b] = edgeParents[e];
        if (a < coarseCount && b < coarseCount) {
            const Vec3 dA = newCoarse.vertices[a] - prevCoarse.vertices[a];
            const Vec3 dB = newCoarse.vertices[b] - prevCoarse.vertices[b];
            const Vec3 avgDelta = (dA + dB) * 0.5f;
            if (isFinite(avgDelta)) {
                fineMesh.vertices[coarseCount + e] += avgDelta;
            }
            if (a < newCoarse.colors.size() && b < newCoarse.colors.size()) {
                fineMesh.colors[coarseCount + e] = (newCoarse.colors[a] + newCoarse.colors[b]) * 0.5f;
            }
            if (a < newCoarse.masks.size() && b < newCoarse.masks.size()) {
                fineMesh.masks[coarseCount + e] = (newCoarse.masks[a] + newCoarse.masks[b]) * 0.5f;
            }
        }
    }

    recomputeBounds(fineMesh);
    recomputeNormals(fineMesh);
}

void projectFineToCoarse(const Mesh& fineMesh, Mesh& coarseMesh) {
    const std::size_t coarseCount = coarseMesh.vertices.size();
    if (coarseCount == 0 || fineMesh.vertices.size() < coarseCount) {
        return;
    }
    ensureAttributes(coarseMesh);
    for (std::size_t i = 0; i < coarseCount; ++i) {
        if (isFinite(fineMesh.vertices[i])) {
            coarseMesh.vertices[i] = fineMesh.vertices[i];
        }
        if (i < fineMesh.colors.size()) {
            coarseMesh.colors[i] = fineMesh.colors[i];
        }
        if (i < fineMesh.masks.size()) {
            coarseMesh.masks[i] = fineMesh.masks[i];
        }
    }
    recomputeBounds(coarseMesh);
    recomputeNormals(coarseMesh);
}

}  // namespace sculptforge
