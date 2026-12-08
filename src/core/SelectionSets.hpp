#pragma once

#include "core/Mesh.hpp"
#include "core/Vec3.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace sculptforge {

struct SelectionSet {
    std::string name = "Set";
    std::vector<float> masks;
    std::vector<Vec3> morphVertices;
};

// Assigns newGroupId to all triangles whose average vertex mask >= 0.5. Returns count of faces assigned.
std::size_t assignPolygroupFromMask(Mesh& mesh, std::uint16_t newGroupId);

// Assigns polygroups automatically by grouping triangles with normals within angleThresholdDeg.
std::uint16_t autoPolygroupsByNormalAngle(Mesh& mesh, float angleThresholdDeg = 40.0f);

}  // namespace sculptforge
