#pragma once

#include "core/Mesh.hpp"
#include "core/Vec3.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace sculptforge {

struct SelectionSet {
    std::string name = "Set";
    // Topology identity prevents applying per-vertex data to a different mesh
    // that happens to have the same vertex count.
    std::uint64_t topologySignature = 0;
    std::uint32_t vertexCount = 0;
    std::uint32_t indexCount = 0;
    std::uint32_t subdivisionLevel = 0;
    bool fullState = false;
    std::vector<float> masks;
    std::vector<Vec3> colors;
    std::vector<Vec2> uvs;
    std::vector<std::uint16_t> polygroups;
    std::vector<Vec3> morphVertices;
};

// Stable hash over vertex/index counts and ordered triangle indices.
std::uint64_t meshTopologySignature(const Mesh& mesh) noexcept;

// Assigns newGroupId to all triangles whose average vertex mask >= 0.5. Returns count of faces assigned.
std::size_t assignPolygroupFromMask(Mesh& mesh, std::uint16_t newGroupId);

// Assigns polygroups automatically by grouping triangles with normals within angleThresholdDeg.
std::uint16_t autoPolygroupsByNormalAngle(Mesh& mesh, float angleThresholdDeg = 40.0f);

}  // namespace sculptforge
