#include "core/SelectionSets.hpp"

#include <algorithm>
#include <cmath>
#include <queue>
#include <unordered_map>

namespace sculptforge {

namespace {

constexpr std::uint64_t kFnvOffset = 14695981039346656037ull;
constexpr std::uint64_t kFnvPrime = 1099511628211ull;

void hashU32(std::uint64_t& hash, std::uint32_t value) noexcept {
    for (unsigned shift = 0; shift < 32; shift += 8) {
        hash ^= static_cast<std::uint8_t>((value >> shift) & 0xFFu);
        hash *= kFnvPrime;
    }
}

std::uint64_t makeUndirectedEdgeKey(std::uint32_t a, std::uint32_t b) noexcept {
    const std::uint32_t lo = std::min(a, b);
    const std::uint32_t hi = std::max(a, b);
    return (static_cast<std::uint64_t>(lo) << 32u) | static_cast<std::uint64_t>(hi);
}

}  // namespace

std::uint64_t meshTopologySignature(const Mesh& mesh) noexcept {
    std::uint64_t hash = kFnvOffset;
    hashU32(hash, static_cast<std::uint32_t>(mesh.vertices.size()));
    hashU32(hash, static_cast<std::uint32_t>(mesh.indices.size()));
    for (const std::uint32_t index : mesh.indices) {
        hashU32(hash, index);
    }
    return hash;
}

std::size_t assignPolygroupFromMask(Mesh& mesh, std::uint16_t newGroupId) {
    ensureAttributes(mesh);
    const std::size_t triCount = mesh.triangleCount();
    const std::size_t vCount = mesh.vertices.size();
    std::size_t assigned = 0;

    for (std::size_t t = 0; t < triCount; ++t) {
        const std::uint32_t i0 = mesh.indices[t * 3 + 0];
        const std::uint32_t i1 = mesh.indices[t * 3 + 1];
        const std::uint32_t i2 = mesh.indices[t * 3 + 2];
        if (i0 >= vCount || i1 >= vCount || i2 >= vCount) {
            continue;
        }
        const float avgMask = (mesh.masks[i0] + mesh.masks[i1] + mesh.masks[i2]) / 3.0f;
        if (avgMask >= 0.5f) {
            mesh.polygroups[t] = newGroupId;
            ++assigned;
        }
    }
    return assigned;
}

std::uint16_t autoPolygroupsByNormalAngle(Mesh& mesh, float angleThresholdDeg) {
    ensureAttributes(mesh);
    const std::size_t triCount = mesh.triangleCount();
    const std::size_t vCount = mesh.vertices.size();
    if (triCount == 0) {
        return 0;
    }

    std::vector<Vec3> faceNormals(triCount);
    std::unordered_map<std::uint64_t, std::vector<std::uint32_t>> edgeToTris;
    edgeToTris.reserve(triCount * 2);

    for (std::size_t t = 0; t < triCount; ++t) {
        const std::uint32_t i0 = mesh.indices[t * 3 + 0];
        const std::uint32_t i1 = mesh.indices[t * 3 + 1];
        const std::uint32_t i2 = mesh.indices[t * 3 + 2];
        if (i0 >= vCount || i1 >= vCount || i2 >= vCount) {
            continue;
        }
        faceNormals[t] = normalizedOrZero(
            cross(mesh.vertices[i1] - mesh.vertices[i0], mesh.vertices[i2] - mesh.vertices[i0]));
        const auto ti = static_cast<std::uint32_t>(t);
        edgeToTris[makeUndirectedEdgeKey(i0, i1)].push_back(ti);
        edgeToTris[makeUndirectedEdgeKey(i1, i2)].push_back(ti);
        edgeToTris[makeUndirectedEdgeKey(i2, i0)].push_back(ti);
    }

    const float cosThresh = std::cos(std::clamp(angleThresholdDeg, 1.0f, 179.0f) *
                                     (3.14159265358979323846f / 180.0f));
    std::vector<std::uint8_t> visited(triCount, 0u);
    std::uint16_t groupCount = 0;

    for (std::size_t t = 0; t < triCount; ++t) {
        if (visited[t]) {
            continue;
        }
        const std::uint16_t gid = groupCount++;
        std::queue<std::uint32_t> q;
        q.push(static_cast<std::uint32_t>(t));
        visited[t] = 1u;
        mesh.polygroups[t] = gid;

        while (!q.empty()) {
            const std::uint32_t cur = q.front();
            q.pop();
            const std::uint32_t i0 = mesh.indices[cur * 3 + 0];
            const std::uint32_t i1 = mesh.indices[cur * 3 + 1];
            const std::uint32_t i2 = mesh.indices[cur * 3 + 2];
            const std::uint64_t keys[3] = {
                makeUndirectedEdgeKey(i0, i1),
                makeUndirectedEdgeKey(i1, i2),
                makeUndirectedEdgeKey(i2, i0),
            };
            for (const std::uint64_t key : keys) {
                const auto it = edgeToTris.find(key);
                if (it == edgeToTris.end()) continue;
                for (const std::uint32_t nb : it->second) {
                    if (!visited[nb] && dot(faceNormals[cur], faceNormals[nb]) >= cosThresh) {
                        visited[nb] = 1u;
                        mesh.polygroups[nb] = gid;
                        q.push(nb);
                    }
                }
            }
        }
    }

    return groupCount;
}

}  // namespace sculptforge
