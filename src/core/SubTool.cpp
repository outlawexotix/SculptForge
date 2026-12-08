#include "core/SubTool.hpp"

#include <algorithm>
#include <cmath>

namespace sculptforge {

void SubTool::evaluateLayers() {
    if (layers.empty() || layerBaseVertices.size() != mesh.vertices.size()) {
        return;
    }

    mesh.vertices = layerBaseVertices;
    const std::size_t vCount = mesh.vertices.size();

    for (const SculptLayer& layer : layers) {
        if (!layer.visible || !std::isfinite(layer.intensity) || std::abs(layer.intensity) < 1e-6f) {
            continue;
        }
        const float weight = std::clamp(layer.intensity, -1.0f, 2.0f);
        for (const auto& [idx, offset] : layer.positionOffsets) {
            if (idx < vCount && isFinite(offset)) {
                mesh.vertices[idx] += offset * weight;
            }
        }
    }

    recomputeBounds(mesh);
    recomputeNormals(mesh);
    ++geometryRevision;
}

}  // namespace sculptforge
