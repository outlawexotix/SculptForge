#include "core/MeshTopology.hpp"

#include <algorithm>

namespace sculptforge {

std::vector<std::vector<std::uint32_t>> buildVertexAdjacency(const Mesh& mesh) {
    const std::size_t vCount = mesh.vertices.size();
    std::vector<std::vector<std::uint32_t>> adjacency(vCount);
    const std::size_t triCount = mesh.indices.size() / 3;

    for (std::size_t t = 0; t < triCount; ++t) {
        const std::uint32_t i0 = mesh.indices[t * 3 + 0];
        const std::uint32_t i1 = mesh.indices[t * 3 + 1];
        const std::uint32_t i2 = mesh.indices[t * 3 + 2];
        if (i0 >= vCount || i1 >= vCount || i2 >= vCount) {
            continue;
        }
        if (i0 != i1) {
            adjacency[i0].push_back(i1);
            adjacency[i1].push_back(i0);
        }
        if (i1 != i2) {
            adjacency[i1].push_back(i2);
            adjacency[i2].push_back(i1);
        }
        if (i2 != i0) {
            adjacency[i2].push_back(i0);
            adjacency[i0].push_back(i2);
        }
    }

    for (auto& neighbors : adjacency) {
        std::sort(neighbors.begin(), neighbors.end());
        neighbors.erase(std::unique(neighbors.begin(), neighbors.end()), neighbors.end());
    }

    return adjacency;
}

}  // namespace sculptforge
