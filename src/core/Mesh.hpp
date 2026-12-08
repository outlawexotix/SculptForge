#pragma once

#include "core/Vec3.hpp"

#include <cstdint>
#include <span>
#include <vector>

namespace sculptforge {

struct Vec2 {
    float u = 0.0f;
    float v = 0.0f;
    constexpr bool operator==(const Vec2&) const noexcept = default;
};

struct Mesh {
    static constexpr Vec3 kDefaultClayColor{0.72f, 0.69f, 0.65f};

    std::vector<Vec3> vertices;
    std::vector<Vec3> normals;
    std::vector<Vec3> colors;
    std::vector<float> masks;
    std::vector<Vec2> uvs;
    std::vector<std::uint16_t> polygroups;  // Per-triangle group ID
    std::vector<std::uint32_t> indices;
    std::vector<std::vector<std::uint32_t>> adjacency;
    Aabb bounds;

    [[nodiscard]] std::size_t vertexCount() const noexcept { return vertices.size(); }
    [[nodiscard]] std::size_t triangleCount() const noexcept { return indices.size() / 3; }
    [[nodiscard]] bool empty() const noexcept { return vertices.empty() || indices.size() < 3; }
};

void ensureAttributes(Mesh& mesh);
void recomputeBounds(Mesh& mesh);
void recomputeNormals(Mesh& mesh);
void recomputeNormalsForVertices(Mesh& mesh, std::span<const std::uint32_t> touchedVertices);
void rebuildDerivedData(Mesh& mesh);

// Creates a Y-up, X-symmetric spherified subdivided cube with uniform vertex density.
Mesh makeSubdividedSphere(float radius = 1.0f, std::uint32_t subdivisionsPerFace = 16);

}  // namespace sculptforge
