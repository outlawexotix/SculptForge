#pragma once

#include "core/Mesh.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace sculptforge {

struct UvBounds {
    float minU = 0.0f;
    float minV = 0.0f;
    float maxU = 0.0f;
    float maxV = 0.0f;
    [[nodiscard]] float width() const noexcept { return maxU - minU; }
    [[nodiscard]] float height() const noexcept { return maxV - minV; }
};

struct UvIsland {
    std::vector<std::uint32_t> triangles;
    std::vector<std::uint32_t> vertices;
    UvBounds bounds;
    double surfaceArea = 0.0;
    double uvArea = 0.0;
};

struct UvPackOptions {
    std::uint32_t textureResolution = 2048;
    std::uint32_t paddingPixels = 8;
    bool allowQuarterTurn = true;
};

// UV-connected triangle charts. A mesh seam is represented by duplicated vertices
// (as in the existing box unwrap); adjacency across an edge is retained only when
// both UV endpoints match within tolerance.
std::vector<UvIsland> findUvIslands(const Mesh& mesh, float tolerance = 1e-5f);

// Deterministic shelf packer. It keeps each chart's shape and relative texel density,
// normalizes the result into the 0-1 tile, and leaves paddingPixels at the borders.
bool packUvIslands(Mesh& mesh, const UvPackOptions& options = {});
// Packs islands independently inside their current UDIM tile, preserving tile assignments.
bool packUvIslandsByUdim(Mesh& mesh, const UvPackOptions& options = {});

// Cuts UV connectivity across sharp geometric edges by splitting chart vertices.
// Existing UV coordinates are retained so charts can be arranged in UV Studio.
std::size_t cutUvSeamsByAngle(Mesh& mesh, float angleDegrees);

// Moves an island to a numbered UDIM tile (1001 is tile 0). Local UVs are preserved.
bool moveUvIslandToUdim(Mesh& mesh, std::size_t islandIndex, std::uint32_t udim);

// Area-weighted pixels-per-world-unit estimate. Returns 0 when UVs or geometry are invalid.
double measureTexelDensity(const Mesh& mesh, std::uint32_t textureResolution = 2048);

// Uniformly scales the UV layout around its center to the requested pixels-per-world-unit.
bool setTexelDensity(Mesh& mesh, double pixelsPerWorldUnit,
                     std::uint32_t textureResolution = 2048);

bool translateUvIsland(Mesh& mesh, std::size_t islandIndex, float deltaU, float deltaV);
bool scaleUvIsland(Mesh& mesh, std::size_t islandIndex, float scale,
                   float pivotU = 0.5f, float pivotV = 0.5f);
bool rotateUvIsland(Mesh& mesh, std::size_t islandIndex, float radians,
                    float pivotU = 0.5f, float pivotV = 0.5f);

}  // namespace sculptforge
