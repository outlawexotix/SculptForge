#include "core/Remesh.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <queue>
#include <unordered_map>
#include <vector>

namespace sculptforge {

namespace {

struct ClosestTriResult {
    float distSq = std::numeric_limits<float>::infinity();
    float u = 0.0f;
    float v = 0.0f;
    float w = 1.0f;
};

ClosestTriResult closestPointOnTriangle(const Vec3& p,
                                        const Vec3& a,
                                        const Vec3& b,
                                        const Vec3& c) noexcept {
    const Vec3 ab = b - a;
    const Vec3 ac = c - a;
    const Vec3 ap = p - a;

    const float d1 = dot(ab, ap);
    const float d2 = dot(ac, ap);
    if (d1 <= 0.0f && d2 <= 0.0f) {
        return {lengthSq(p - a), 1.0f, 0.0f, 0.0f};
    }

    const Vec3 bp = p - b;
    const float d3 = dot(ab, bp);
    const float d4 = dot(ac, bp);
    if (d3 >= 0.0f && d4 <= d3) {
        return {lengthSq(p - b), 0.0f, 1.0f, 0.0f};
    }

    const float vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
        const float v = d1 / (d1 - d3);
        const Vec3 q = a + ab * v;
        return {lengthSq(p - q), 1.0f - v, v, 0.0f};
    }

    const Vec3 cp = p - c;
    const float d5 = dot(ab, cp);
    const float d6 = dot(ac, cp);
    if (d6 >= 0.0f && d5 <= d6) {
        return {lengthSq(p - c), 0.0f, 0.0f, 1.0f};
    }

    const float vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
        const float w = d2 / (d2 - d6);
        const Vec3 q = a + ac * w;
        return {lengthSq(p - q), 1.0f - w, 0.0f, w};
    }

    const float va = d3 * d6 - d5 * d4;
    if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) {
        const float w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        const Vec3 q = b + (c - b) * w;
        return {lengthSq(p - q), 0.0f, 1.0f - w, w};
    }

    const float denom = 1.0f / (va + vb + vc);
    const float v = vb * denom;
    const float w = vc * denom;
    const float u = 1.0f - v - w;
    const Vec3 q = a * u + b * v + c * w;
    return {lengthSq(p - q), u, v, w};
}

}  // namespace

Mesh voxelRemesh(const Mesh& input, std::uint32_t resolution) {
    if (input.empty() || !input.bounds.valid) {
        return input;
    }

    const std::uint32_t res = std::clamp(resolution, 12u, 96u);
    const Vec3 size = input.bounds.max - input.bounds.min;
    const float maxExtent = std::max({size.x, size.y, size.z, 1e-3f});
    const float voxelSize = maxExtent / static_cast<float>(res - 4u);

    const Vec3 pad{voxelSize * 2.5f, voxelSize * 2.5f, voxelSize * 2.5f};
    const Vec3 origin = input.bounds.min - pad;
    const Vec3 totalExtent = (input.bounds.max + pad) - origin;

    const std::uint32_t nx = std::clamp(static_cast<std::uint32_t>(std::ceil(totalExtent.x / voxelSize)) + 1u, 6u, res + 4u);
    const std::uint32_t ny = std::clamp(static_cast<std::uint32_t>(std::ceil(totalExtent.y / voxelSize)) + 1u, 6u, res + 4u);
    const std::uint32_t nz = std::clamp(static_cast<std::uint32_t>(std::ceil(totalExtent.z / voxelSize)) + 1u, 6u, res + 4u);

    auto gridIdx = [nx, ny](std::uint32_t x, std::uint32_t y, std::uint32_t z) noexcept -> std::size_t {
        return (static_cast<std::size_t>(z) * ny + y) * nx + x;
    };

    const std::size_t totalNodes = static_cast<std::size_t>(nx) * ny * nz;
    std::vector<float> distSqGrid(totalNodes, std::numeric_limits<float>::infinity());
    std::vector<Vec3> colorGrid(totalNodes, Mesh::kDefaultClayColor);
    std::vector<float> maskGrid(totalNodes, 0.0f);

    // 1. Scanline X-ray parity crossings per (y, z) + narrow-band unsigned distance & attribute transfer.
    std::vector<std::vector<float>> xCrossings(static_cast<std::size_t>(ny) * nz);
    const std::size_t triCount = input.triangleCount();
    const std::size_t vCount = input.vertices.size();
    constexpr int kBand = 2;

    for (std::size_t t = 0; t < triCount; ++t) {
        const std::uint32_t i0 = input.indices[t * 3 + 0];
        const std::uint32_t i1 = input.indices[t * 3 + 1];
        const std::uint32_t i2 = input.indices[t * 3 + 2];
        if (i0 >= vCount || i1 >= vCount || i2 >= vCount) {
            continue;
        }
        const Vec3& a = input.vertices[i0];
        const Vec3& b = input.vertices[i1];
        const Vec3& c = input.vertices[i2];

        const Vec3 tMin{std::min({a.x, b.x, c.x}), std::min({a.y, b.y, c.y}), std::min({a.z, b.z, c.z})};
        const Vec3 tMax{std::max({a.x, b.x, c.x}), std::max({a.y, b.y, c.y}), std::max({a.z, b.z, c.z})};

        const int x0 = std::max(0, static_cast<int>(std::floor((tMin.x - origin.x) / voxelSize)) - kBand);
        const int y0 = std::max(0, static_cast<int>(std::floor((tMin.y - origin.y) / voxelSize)) - kBand);
        const int z0 = std::max(0, static_cast<int>(std::floor((tMin.z - origin.z) / voxelSize)) - kBand);
        const int x1 = std::min(static_cast<int>(nx) - 1, static_cast<int>(std::ceil((tMax.x - origin.x) / voxelSize)) + kBand);
        const int y1 = std::min(static_cast<int>(ny) - 1, static_cast<int>(std::ceil((tMax.y - origin.y) / voxelSize)) + kBand);
        const int z1 = std::min(static_cast<int>(nz) - 1, static_cast<int>(std::ceil((tMax.z - origin.z) / voxelSize)) + kBand);

        const Vec3 c0 = (i0 < input.colors.size()) ? input.colors[i0] : Mesh::kDefaultClayColor;
        const Vec3 c1 = (i1 < input.colors.size()) ? input.colors[i1] : Mesh::kDefaultClayColor;
        const Vec3 c2 = (i2 < input.colors.size()) ? input.colors[i2] : Mesh::kDefaultClayColor;
        const float m0 = (i0 < input.masks.size()) ? input.masks[i0] : 0.0f;
        const float m1 = (i1 < input.masks.size()) ? input.masks[i1] : 0.0f;
        const float m2 = (i2 < input.masks.size()) ? input.masks[i2] : 0.0f;

        for (int z = z0; z <= z1; ++z) {
            const float wz = origin.z + static_cast<float>(z) * voxelSize;
            for (int y = y0; y <= y1; ++y) {
                const float wy = origin.y + static_cast<float>(y) * voxelSize;
                for (int x = x0; x <= x1; ++x) {
                    const float wx = origin.x + static_cast<float>(x) * voxelSize;
                    const auto resDist = closestPointOnTriangle(Vec3{wx, wy, wz}, a, b, c);
                    const std::size_t gi = gridIdx(static_cast<std::uint32_t>(x),
                                                   static_cast<std::uint32_t>(y),
                                                   static_cast<std::uint32_t>(z));
                    if (resDist.distSq < distSqGrid[gi]) {
                        distSqGrid[gi] = resDist.distSq;
                        colorGrid[gi] = c0 * resDist.u + c1 * resDist.v + c2 * resDist.w;
                        maskGrid[gi] = m0 * resDist.u + m1 * resDist.v + m2 * resDist.w;
                    }
                }
            }
        }

        // Exact YZ ray intersection along +X for inside/outside parity.
        // Slight deterministic jitter avoids hitting shared edges/vertices exactly.
        const int ry0 = std::max(0, static_cast<int>(std::floor((tMin.y - origin.y) / voxelSize)));
        const int ry1 = std::min(static_cast<int>(ny) - 1, static_cast<int>(std::ceil((tMax.y - origin.y) / voxelSize)));
        const int rz0 = std::max(0, static_cast<int>(std::floor((tMin.z - origin.z) / voxelSize)));
        const int rz1 = std::min(static_cast<int>(nz) - 1, static_cast<int>(std::ceil((tMax.z - origin.z) / voxelSize)));

        const float dy1 = b.y - a.y, dz1 = b.z - a.z;
        const float dy2 = c.y - a.y, dz2 = c.z - a.z;
        const float det = dy1 * dz2 - dz1 * dy2;
        if (std::abs(det) < 1e-10f) {
            continue;
        }
        const float invDet = 1.0f / det;

        for (int z = rz0; z <= rz1; ++z) {
            const float pz = origin.z + static_cast<float>(z) * voxelSize + 1.37e-5f;
            for (int y = ry0; y <= ry1; ++y) {
                const float py = origin.y + static_cast<float>(y) * voxelSize + 2.11e-5f;
                const float qy = py - a.y;
                const float qz = pz - a.z;
                const float u = (qy * dz2 - qz * dy2) * invDet;
                const float v = (dy1 * qz - dz1 * qy) * invDet;
                if (u >= 0.0f && v >= 0.0f && (u + v) <= 1.0f) {
                    const float hitX = a.x + u * (b.x - a.x) + v * (c.x - a.x);
                    xCrossings[static_cast<std::size_t>(z) * ny + static_cast<std::size_t>(y)].push_back(hitX);
                }
            }
        }
    }

    // 2. Build signed distance field.
    std::vector<float> sdf(totalNodes, voxelSize * 4.0f);
    for (std::uint32_t z = 0; z < nz; ++z) {
        for (std::uint32_t y = 0; y < ny; ++y) {
            auto& hits = xCrossings[static_cast<std::size_t>(z) * ny + y];
            std::sort(hits.begin(), hits.end());
            std::size_t hitIdx = 0;
            bool inside = false;
            for (std::uint32_t x = 0; x < nx; ++x) {
                const float wx = origin.x + static_cast<float>(x) * voxelSize;
                while (hitIdx < hits.size() && hits[hitIdx] <= wx) {
                    inside = !inside;
                    ++hitIdx;
                }
                const std::size_t gi = gridIdx(x, y, z);
                const float unsignedD = std::isfinite(distSqGrid[gi])
                                            ? std::sqrt(distSqGrid[gi])
                                            : (voxelSize * 4.0f);
                sdf[gi] = inside ? -unsignedD : unsignedD;
            }
        }
    }

    // 3. Surface Nets: one vertex per sign-changing voxel cell.
    constexpr int kCubeCorners[8][3] = {
        {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0},
        {0, 0, 1}, {1, 0, 1}, {0, 1, 1}, {1, 1, 1},
    };
    constexpr int kCubeEdges[12][2] = {
        {0, 1}, {2, 3}, {4, 5}, {6, 7},
        {0, 2}, {1, 3}, {4, 6}, {5, 7},
        {0, 4}, {1, 5}, {2, 6}, {3, 7},
    };

    const std::uint32_t cxCount = nx - 1;
    const std::uint32_t cyCount = ny - 1;
    const std::uint32_t czCount = nz - 1;
    auto cellIdx = [cxCount, cyCount](std::uint32_t x, std::uint32_t y, std::uint32_t z) noexcept -> std::size_t {
        return (static_cast<std::size_t>(z) * cyCount + y) * cxCount + x;
    };

    std::vector<std::int32_t> cellVertex(static_cast<std::size_t>(cxCount) * cyCount * czCount, -1);
    Mesh out;

    for (std::uint32_t z = 0; z < czCount; ++z) {
        for (std::uint32_t y = 0; y < cyCount; ++y) {
            for (std::uint32_t x = 0; x < cxCount; ++x) {
                float vals[8];
                int negCount = 0;
                for (int c = 0; c < 8; ++c) {
                    vals[c] = sdf[gridIdx(x + kCubeCorners[c][0],
                                          y + kCubeCorners[c][1],
                                          z + kCubeCorners[c][2])];
                    if (vals[c] < 0.0f) {
                        ++negCount;
                    }
                }
                if (negCount == 0 || negCount == 8) {
                    continue;
                }

                Vec3 posSum{};
                Vec3 colSum{};
                float maskSum = 0.0f;
                int crossings = 0;

                for (int e = 0; e < 12; ++e) {
                    const int cA = kCubeCorners[kCubeEdges[e][0]][0];
                    const int cB = kCubeCorners[kCubeEdges[e][1]][0];
                    (void)cA;
                    (void)cB;
                    const int aIdx = kCubeEdges[e][0];
                    const int bIdx = kCubeEdges[e][1];
                    const float va = vals[aIdx];
                    const float vb = vals[bIdx];
                    if ((va < 0.0f) == (vb < 0.0f)) {
                        continue;
                    }
                    const float denom = va - vb;
                    const float t = (std::abs(denom) > 1e-8f) ? std::clamp(va / denom, 0.0f, 1.0f) : 0.5f;

                    const Vec3 pa{
                        origin.x + static_cast<float>(x + kCubeCorners[aIdx][0]) * voxelSize,
                        origin.y + static_cast<float>(y + kCubeCorners[aIdx][1]) * voxelSize,
                        origin.z + static_cast<float>(z + kCubeCorners[aIdx][2]) * voxelSize,
                    };
                    const Vec3 pb{
                        origin.x + static_cast<float>(x + kCubeCorners[bIdx][0]) * voxelSize,
                        origin.y + static_cast<float>(y + kCubeCorners[bIdx][1]) * voxelSize,
                        origin.z + static_cast<float>(z + kCubeCorners[bIdx][2]) * voxelSize,
                    };
                    posSum += pa + (pb - pa) * t;

                    const std::size_t ga = gridIdx(x + kCubeCorners[aIdx][0],
                                                   y + kCubeCorners[aIdx][1],
                                                   z + kCubeCorners[aIdx][2]);
                    const std::size_t gb = gridIdx(x + kCubeCorners[bIdx][0],
                                                   y + kCubeCorners[bIdx][1],
                                                   z + kCubeCorners[bIdx][2]);
                    colSum += colorGrid[ga] * (1.0f - t) + colorGrid[gb] * t;
                    maskSum += maskGrid[ga] * (1.0f - t) + maskGrid[gb] * t;
                    ++crossings;
                }

                if (crossings > 0) {
                    const float invC = 1.0f / static_cast<float>(crossings);
                    const auto vIdx = static_cast<std::int32_t>(out.vertices.size());
                    cellVertex[cellIdx(x, y, z)] = vIdx;
                    out.vertices.push_back(posSum * invC);
                    out.colors.push_back(colSum * invC);
                    out.masks.push_back(std::clamp(maskSum * invC, 0.0f, 1.0f));
                }
            }
        }
    }

    auto emitQuad = [&](std::int32_t v0, std::int32_t v1, std::int32_t v2, std::int32_t v3, bool flip) {
        if (v0 < 0 || v1 < 0 || v2 < 0 || v3 < 0) {
            return;
        }
        const auto a = static_cast<std::uint32_t>(v0);
        const auto b = static_cast<std::uint32_t>(v1);
        const auto c = static_cast<std::uint32_t>(v2);
        const auto d = static_cast<std::uint32_t>(v3);
        if (!flip) {
            out.indices.push_back(a);
            out.indices.push_back(b);
            out.indices.push_back(c);
            out.indices.push_back(a);
            out.indices.push_back(c);
            out.indices.push_back(d);
        } else {
            out.indices.push_back(a);
            out.indices.push_back(c);
            out.indices.push_back(b);
            out.indices.push_back(a);
            out.indices.push_back(d);
            out.indices.push_back(c);
        }
    };

    // 4. Emit quads across interior sign-changing grid edges.
    for (std::uint32_t z = 1; z < czCount; ++z) {
        for (std::uint32_t y = 1; y < cyCount; ++y) {
            for (std::uint32_t x = 1; x < cxCount; ++x) {
                const float v000 = sdf[gridIdx(x, y, z)];
                // X-edge: (x, y, z) -> (x+1, y, z)
                if (x + 1 < nx) {
                    const float v100 = sdf[gridIdx(x + 1, y, z)];
                    if ((v000 < 0.0f) != (v100 < 0.0f)) {
                        emitQuad(cellVertex[cellIdx(x, y - 1, z - 1)],
                                 cellVertex[cellIdx(x, y, z - 1)],
                                 cellVertex[cellIdx(x, y, z)],
                                 cellVertex[cellIdx(x, y - 1, z)],
                                 v000 > 0.0f);
                    }
                }
                // Y-edge: (x, y, z) -> (x, y+1, z)
                if (y + 1 < ny) {
                    const float v010 = sdf[gridIdx(x, y + 1, z)];
                    if ((v000 < 0.0f) != (v010 < 0.0f)) {
                        emitQuad(cellVertex[cellIdx(x - 1, y, z - 1)],
                                 cellVertex[cellIdx(x - 1, y, z)],
                                 cellVertex[cellIdx(x, y, z)],
                                 cellVertex[cellIdx(x, y, z - 1)],
                                 v000 > 0.0f);
                    }
                }
                // Z-edge: (x, y, z) -> (x, y, z+1)
                if (z + 1 < nz) {
                    const float v001 = sdf[gridIdx(x, y, z + 1)];
                    if ((v000 < 0.0f) != (v001 < 0.0f)) {
                        emitQuad(cellVertex[cellIdx(x - 1, y - 1, z)],
                                 cellVertex[cellIdx(x, y - 1, z)],
                                 cellVertex[cellIdx(x, y, z)],
                                 cellVertex[cellIdx(x - 1, y, z)],
                                 v000 > 0.0f);
                    }
                }
            }
        }
    }

    if (out.empty()) {
        return input;
    }
    rebuildDerivedData(out);
    return out;
}

Mesh guidedQuadRemesh(const Mesh& input, std::uint32_t resolution, float guideAngleDegrees) {
    if (input.empty() || !std::isfinite(guideAngleDegrees)) return {};
    const float angle = guideAngleDegrees * 0.01745329251994329577f;
    const float cosine = std::cos(angle);
    const float sine = std::sin(angle);
    Mesh oriented = input;
    for (auto& vertex : oriented.vertices) {
        const float x = vertex.x;
        const float z = vertex.z;
        vertex.x = cosine * x - sine * z;
        vertex.z = sine * x + cosine * z;
    }
    rebuildDerivedData(oriented);
    Mesh output = voxelRemesh(oriented, resolution);
    if (output.empty()) return {};
    for (auto& vertex : output.vertices) {
        const float x = vertex.x;
        const float z = vertex.z;
        vertex.x = cosine * x + sine * z;
        vertex.z = -sine * x + cosine * z;
    }
    rebuildDerivedData(output);
    return output;
}

Mesh guidedQuadRemesh(const Mesh& input, std::uint32_t resolution,
                      std::span<const std::vector<Vec3>> guideCurves) {
    if (guideCurves.empty()) return guidedQuadRemesh(input, resolution, 0.0f);
    double directionX = 0.0;
    double directionZ = 0.0;
    for (const auto& curve : guideCurves) {
        if (curve.size() < 2) continue;
        for (std::size_t i = 1; i < curve.size(); ++i) {
            const Vec3 delta = curve[i] - curve[i - 1];
            if (!isFinite(curve[i]) || !isFinite(curve[i - 1]) || !isFinite(delta)) continue;
            const float projectedLength = std::sqrt(delta.x * delta.x + delta.z * delta.z);
            if (projectedLength <= 1e-5f) continue;
            directionX += static_cast<double>(delta.x / projectedLength) * projectedLength;
            directionZ += static_cast<double>(delta.z / projectedLength) * projectedLength;
        }
    }
    if (std::abs(directionX) + std::abs(directionZ) <= 1e-8) return {};
    const float angle = static_cast<float>(
        std::atan2(-directionZ, directionX) * 57.29577951308232);
    return guidedQuadRemesh(input, resolution, angle);
}

Mesh decimateMesh(const Mesh& input, float targetRatio) {
    if (input.empty() || input.triangleCount() <= 8) {
        return input;
    }

    const float ratio = std::clamp(targetRatio, 0.05f, 0.98f);
    const std::size_t initialTris = input.triangleCount();
    const std::size_t targetTris = std::max<std::size_t>(
        4u, static_cast<std::size_t>(std::lround(static_cast<double>(initialTris) * ratio)));
    if (targetTris >= initialTris) {
        return input;
    }

    std::vector<Vec3> verts = input.vertices;
    std::vector<Vec3> colors = input.colors;
    std::vector<float> masks = input.masks;
    if (colors.size() != verts.size()) colors.assign(verts.size(), Mesh::kDefaultClayColor);
    if (masks.size() != verts.size()) masks.assign(verts.size(), 0.0f);

    struct Tri {
        std::uint32_t v[3];
        bool alive = true;
    };
    std::vector<Tri> tris(initialTris);
    std::vector<std::vector<std::uint32_t>> vertTris(verts.size());

    for (std::size_t t = 0; t < initialTris; ++t) {
        tris[t].v[0] = input.indices[t * 3 + 0];
        tris[t].v[1] = input.indices[t * 3 + 1];
        tris[t].v[2] = input.indices[t * 3 + 2];
        for (int k = 0; k < 3; ++k) {
            if (tris[t].v[k] < verts.size()) {
                vertTris[tris[t].v[k]].push_back(static_cast<std::uint32_t>(t));
            }
        }
    }

    std::vector<std::uint32_t> remap(verts.size());
    for (std::size_t i = 0; i < verts.size(); ++i) {
        remap[i] = static_cast<std::uint32_t>(i);
    }
    auto findRoot = [&](std::uint32_t v) {
        while (remap[v] != v) {
            remap[v] = remap[remap[v]];
            v = remap[v];
        }
        return v;
    };

    struct EdgeCandidate {
        float cost = 0.0f;
        std::uint32_t u = 0;
        std::uint32_t v = 0;
        bool operator>(const EdgeCandidate& rhs) const noexcept { return cost > rhs.cost; }
    };

    std::priority_queue<EdgeCandidate, std::vector<EdgeCandidate>, std::greater<EdgeCandidate>> pq;
    for (std::size_t t = 0; t < initialTris; ++t) {
        for (int e = 0; e < 3; ++e) {
            const std::uint32_t a = tris[t].v[e];
            const std::uint32_t b = tris[t].v[(e + 1) % 3];
            if (a < b && b < verts.size()) {
                const float lenSq = lengthSq(verts[a] - verts[b]);
                float normalPenalty = 1.0f;
                if (a < input.normals.size() && b < input.normals.size()) {
                    const float align = std::clamp(dot(input.normals[a], input.normals[b]), -1.0f, 1.0f);
                    normalPenalty = 1.0f + (1.0f - align) * 2.0f;
                }
                pq.push(EdgeCandidate{lenSq * normalPenalty, a, b});
            }
        }
    }

    std::size_t liveTris = initialTris;
    while (liveTris > targetTris && !pq.empty()) {
        const EdgeCandidate top = pq.top();
        pq.pop();

        const std::uint32_t u = findRoot(top.u);
        const std::uint32_t v = findRoot(top.v);
        if (u == v) {
            continue;
        }

        // Collapse v into u at midpoint.
        verts[u] = (verts[u] + verts[v]) * 0.5f;
        colors[u] = (colors[u] + colors[v]) * 0.5f;
        masks[u] = (masks[u] + masks[v]) * 0.5f;
        remap[v] = u;

        for (const std::uint32_t tIdx : vertTris[v]) {
            Tri& tri = tris[tIdx];
            if (!tri.alive) {
                continue;
            }
            for (int k = 0; k < 3; ++k) {
                if (findRoot(tri.v[k]) == u) {
                    tri.v[k] = u;
                }
            }
            if (tri.v[0] == tri.v[1] || tri.v[1] == tri.v[2] || tri.v[2] == tri.v[0]) {
                tri.alive = false;
                if (liveTris > 0) {
                    --liveTris;
                }
            } else {
                vertTris[u].push_back(tIdx);
            }
        }
        vertTris[v].clear();
    }

    // Compact surviving vertices & triangles.
    Mesh out;
    std::vector<std::int32_t> newIndex(verts.size(), -1);
    for (const Tri& tri : tris) {
        if (!tri.alive) {
            continue;
        }
        std::uint32_t idx[3];
        for (int k = 0; k < 3; ++k) {
            const std::uint32_t r = findRoot(tri.v[k]);
            if (newIndex[r] < 0) {
                newIndex[r] = static_cast<std::int32_t>(out.vertices.size());
                out.vertices.push_back(verts[r]);
                out.colors.push_back(colors[r]);
                out.masks.push_back(masks[r]);
            }
            idx[k] = static_cast<std::uint32_t>(newIndex[r]);
        }
        if (idx[0] != idx[1] && idx[1] != idx[2] && idx[2] != idx[0]) {
            out.indices.push_back(idx[0]);
            out.indices.push_back(idx[1]);
            out.indices.push_back(idx[2]);
        }
    }

    if (out.empty()) {
        return input;
    }
    rebuildDerivedData(out);
    return out;
}

}  // namespace sculptforge
