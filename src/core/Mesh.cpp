#include "core/Mesh.hpp"
#include "core/MeshTopology.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <unordered_map>

namespace sculptforge {

namespace {

struct LatticeKey {
    int x = 0;
    int y = 0;
    int z = 0;

    bool operator==(const LatticeKey& rhs) const noexcept = default;
};

struct LatticeKeyHash {
    std::size_t operator()(const LatticeKey& k) const noexcept {
        std::size_t h = static_cast<std::size_t>(k.x + 100000);
        h = h * 73856093u ^ static_cast<std::size_t>(k.y + 100000) * 19349663u;
        h = h ^ static_cast<std::size_t>(k.z + 100000) * 83492791u;
        return h;
    }
};

}  // namespace

void recomputeBounds(Mesh& mesh) {
    mesh.bounds.reset();
    for (const Vec3& v : mesh.vertices) {
        mesh.bounds.expand(v);
    }
}

void recomputeNormals(Mesh& mesh) {
    const std::size_t vCount = mesh.vertices.size();
    mesh.normals.assign(vCount, Vec3{});

    const std::size_t triCount = mesh.indices.size() / 3;
    for (std::size_t t = 0; t < triCount; ++t) {
        const std::uint32_t i0 = mesh.indices[t * 3 + 0];
        const std::uint32_t i1 = mesh.indices[t * 3 + 1];
        const std::uint32_t i2 = mesh.indices[t * 3 + 2];
        if (i0 >= vCount || i1 >= vCount || i2 >= vCount) {
            continue;
        }
        const Vec3 e1 = mesh.vertices[i1] - mesh.vertices[i0];
        const Vec3 e2 = mesh.vertices[i2] - mesh.vertices[i0];
        const Vec3 faceNormal = cross(e1, e2);
        if (!isFinite(faceNormal)) {
            continue;
        }
        mesh.normals[i0] += faceNormal;
        mesh.normals[i1] += faceNormal;
        mesh.normals[i2] += faceNormal;
    }

    for (Vec3& n : mesh.normals) {
        n = normalizedOrZero(n);
    }
}

void recomputeNormalsForVertices(Mesh& mesh, std::span<const std::uint32_t> touchedVertices) {
    if (touchedVertices.empty() || mesh.vertices.empty()) {
        return;
    }
    // For Phase 1 mesh sizes, full normal recompute is fast, exact, and avoids
    // maintaining a separate vertex-to-triangle incidence table.
    recomputeNormals(mesh);
}

void ensureAttributes(Mesh& mesh) {
    const std::size_t vCount = mesh.vertices.size();
    if (mesh.colors.size() != vCount) {
        mesh.colors.resize(vCount, Mesh::kDefaultClayColor);
    }
    if (mesh.masks.size() != vCount) {
        mesh.masks.resize(vCount, 0.0f);
    }
    const std::size_t triCount = mesh.triangleCount();
    if (mesh.polygroups.size() != triCount) {
        mesh.polygroups.resize(triCount, 0u);
    }
}

void rebuildDerivedData(Mesh& mesh) {
    ensureAttributes(mesh);
    recomputeBounds(mesh);
    mesh.adjacency = buildVertexAdjacency(mesh);
    recomputeNormals(mesh);
}

Mesh makeSubdividedSphere(float radius, std::uint32_t subdivisionsPerFace) {
    if (!std::isfinite(radius) || radius <= 0.0f) {
        radius = 1.0f;
    }
    const std::uint32_t n = std::clamp(subdivisionsPerFace, 1u, 128u);
    const int nInt = static_cast<int>(n);

    Mesh mesh;
    std::unordered_map<LatticeKey, std::uint32_t, LatticeKeyHash> vertexMap;
    vertexMap.reserve(6u * n * n + 2u);

    auto getOrCreateVertex = [&](int lx, int ly, int lz) -> std::uint32_t {
        const LatticeKey key{lx, ly, lz};
        if (const auto it = vertexMap.find(key); it != vertexMap.end()) {
            return it->second;
        }
        const float fx = static_cast<float>(lx) / static_cast<float>(nInt);
        const float fy = static_cast<float>(ly) / static_cast<float>(nInt);
        const float fz = static_cast<float>(lz) / static_cast<float>(nInt);

        // Cube-to-sphere mapping (preserves exact X-axis symmetry and uniform cell area).
        const float x2 = fx * fx;
        const float y2 = fy * fy;
        const float z2 = fz * fz;
        Vec3 p{
            fx * std::sqrt(std::max(0.0f, 1.0f - y2 * 0.5f - z2 * 0.5f + (y2 * z2) / 3.0f)),
            fy * std::sqrt(std::max(0.0f, 1.0f - z2 * 0.5f - x2 * 0.5f + (z2 * x2) / 3.0f)),
            fz * std::sqrt(std::max(0.0f, 1.0f - x2 * 0.5f - y2 * 0.5f + (x2 * y2) / 3.0f)),
        };
        p = normalizedOrZero(p) * radius;
        if (lx == 0) {
            p.x = 0.0f;
        }

        const auto index = static_cast<std::uint32_t>(mesh.vertices.size());
        mesh.vertices.push_back(p);
        vertexMap.emplace(key, index);
        return index;
    };

    struct FaceSpec {
        int normal[3];
        int uAxis[3];
        int vAxis[3];
    };

    // Right-handed outward CCW winding for all 6 faces (uAxis x vAxis == normal).
    constexpr std::array<FaceSpec, 6> kFaces{{
        {{1, 0, 0}, {0, 0, -1}, {0, 1, 0}},   // +X
        {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}},   // -X
        {{0, 1, 0}, {1, 0, 0}, {0, 0, -1}},   // +Y
        {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}},   // -Y
        {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}},    // +Z
        {{0, 0, -1}, {-1, 0, 0}, {0, 1, 0}},  // -Z
    }};

    mesh.indices.reserve(6u * n * n * 6u);

    for (const FaceSpec& face : kFaces) {
        auto gridVertex = [&](int iu, int iv) -> std::uint32_t {
            const int su = -nInt + 2 * iu;
            const int sv = -nInt + 2 * iv;
            const int lx = face.normal[0] * nInt + face.uAxis[0] * su + face.vAxis[0] * sv;
            const int ly = face.normal[1] * nInt + face.uAxis[1] * su + face.vAxis[1] * sv;
            const int lz = face.normal[2] * nInt + face.uAxis[2] * su + face.vAxis[2] * sv;
            return getOrCreateVertex(lx, ly, lz);
        };

        for (int iv = 0; iv < nInt; ++iv) {
            for (int iu = 0; iu < nInt; ++iu) {
                const std::uint32_t v00 = gridVertex(iu, iv);
                const std::uint32_t v10 = gridVertex(iu + 1, iv);
                const std::uint32_t v11 = gridVertex(iu + 1, iv + 1);
                const std::uint32_t v01 = gridVertex(iu, iv + 1);

                // Mirror diagonal orientation across x = 0 so triangulation is X-symmetric.
                const float cx = (mesh.vertices[v00].x + mesh.vertices[v10].x +
                                  mesh.vertices[v11].x + mesh.vertices[v01].x) *
                                 0.25f;
                if (cx >= 0.0f) {
                    mesh.indices.push_back(v00);
                    mesh.indices.push_back(v10);
                    mesh.indices.push_back(v11);

                    mesh.indices.push_back(v00);
                    mesh.indices.push_back(v11);
                    mesh.indices.push_back(v01);
                } else {
                    mesh.indices.push_back(v00);
                    mesh.indices.push_back(v10);
                    mesh.indices.push_back(v01);

                    mesh.indices.push_back(v10);
                    mesh.indices.push_back(v11);
                    mesh.indices.push_back(v01);
                }
            }
        }
    }

    rebuildDerivedData(mesh);
    return mesh;
}

}  // namespace sculptforge
