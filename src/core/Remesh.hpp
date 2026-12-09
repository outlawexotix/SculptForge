#pragma once

#include "core/Mesh.hpp"

#include <cstdint>

namespace sculptforge {

// Rebuilds the mesh as an isotropic watertight triangle mesh via Surface Nets over a voxel SDF,
// transferring vertex colors and masks from the source surface.
Mesh voxelRemesh(const Mesh& input, std::uint32_t resolution = 40);

// Samples the voxel surface in a user-guided orientation, retaining the paired
// triangles emitted for each Surface Nets quad in the triangle mesh representation.
Mesh guidedQuadRemesh(const Mesh& input, std::uint32_t resolution = 40,
                      float guideAngleDegrees = 0.0f);

// Reduces triangle count toward input.triangleCount() * targetRatio via curvature-weighted edge collapse.
Mesh decimateMesh(const Mesh& input, float targetRatio = 0.5f);

}  // namespace sculptforge
