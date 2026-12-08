#include "core/MeshPicker.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace sculptforge {

namespace {

bool rayIntersectsAabb(const Vec3& origin,
                       const Vec3& invDir,
                       const Aabb& box,
                       float maxT) noexcept {
    if (!box.valid) {
        return false;
    }
    const float tx1 = (box.min.x - origin.x) * invDir.x;
    const float tx2 = (box.max.x - origin.x) * invDir.x;
    float tmin = std::min(tx1, tx2);
    float tmax = std::max(tx1, tx2);

    const float ty1 = (box.min.y - origin.y) * invDir.y;
    const float ty2 = (box.max.y - origin.y) * invDir.y;
    tmin = std::max(tmin, std::min(ty1, ty2));
    tmax = std::min(tmax, std::max(ty1, ty2));

    const float tz1 = (box.min.z - origin.z) * invDir.z;
    const float tz2 = (box.max.z - origin.z) * invDir.z;
    tmin = std::max(tmin, std::min(tz1, tz2));
    tmax = std::min(tmax, std::max(tz1, tz2));

    return tmax >= std::max(0.0f, tmin) && tmin <= maxT;
}

bool rayIntersectsTriangle(const Vec3& origin,
                           const Vec3& dir,
                           const Vec3& v0,
                           const Vec3& v1,
                           const Vec3& v2,
                           float& outT,
                           float& outU,
                           float& outV) noexcept {
    constexpr float kEps = 1e-7f;
    const Vec3 e1 = v1 - v0;
    const Vec3 e2 = v2 - v0;
    const Vec3 pvec = cross(dir, e2);
    const float det = dot(e1, pvec);
    if (std::abs(det) < kEps) {
        return false;
    }
    const float invDet = 1.0f / det;
    const Vec3 tvec = origin - v0;
    const float u = dot(tvec, pvec) * invDet;
    if (u < 0.0f || u > 1.0f) {
        return false;
    }
    const Vec3 qvec = cross(tvec, e1);
    const float v = dot(dir, qvec) * invDet;
    if (v < 0.0f || u + v > 1.0f) {
        return false;
    }
    const float t = dot(e2, qvec) * invDet;
    if (t <= kEps) {
        return false;
    }
    outT = t;
    outU = u;
    outV = v;
    return true;
}

}  // namespace

void MeshPicker::clear() noexcept {
    m_triOrder.clear();
    m_nodes.clear();
}

void MeshPicker::build(const Mesh& mesh) {
    clear();
    const std::size_t triCount = mesh.triangleCount();
    if (triCount == 0 || mesh.vertices.empty()) {
        return;
    }

    m_triOrder.resize(triCount);
    for (std::size_t i = 0; i < triCount; ++i) {
        m_triOrder[i] = static_cast<std::uint32_t>(i);
    }

    m_nodes.reserve(triCount * 2);
    buildNode(mesh, 0, static_cast<std::uint32_t>(triCount));
}

std::uint32_t MeshPicker::buildNode(const Mesh& mesh, std::uint32_t start, std::uint32_t count) {
    const auto nodeIndex = static_cast<std::uint32_t>(m_nodes.size());
    m_nodes.push_back(BvhNode{});

    Aabb bounds;
    Aabb centroidBounds;
    const std::size_t vCount = mesh.vertices.size();

    for (std::uint32_t i = 0; i < count; ++i) {
        const std::uint32_t tri = m_triOrder[start + i];
        const std::uint32_t i0 = mesh.indices[tri * 3 + 0];
        const std::uint32_t i1 = mesh.indices[tri * 3 + 1];
        const std::uint32_t i2 = mesh.indices[tri * 3 + 2];
        if (i0 >= vCount || i1 >= vCount || i2 >= vCount) {
            continue;
        }
        const Vec3& v0 = mesh.vertices[i0];
        const Vec3& v1 = mesh.vertices[i1];
        const Vec3& v2 = mesh.vertices[i2];
        bounds.expand(v0);
        bounds.expand(v1);
        bounds.expand(v2);
        centroidBounds.expand((v0 + v1 + v2) * (1.0f / 3.0f));
    }

    m_nodes[nodeIndex].bounds = bounds;

    constexpr std::uint32_t kLeafSize = 8;
    if (count <= kLeafSize || !centroidBounds.valid) {
        m_nodes[nodeIndex].leftFirst = start;
        m_nodes[nodeIndex].triCount = count;
        return nodeIndex;
    }

    const Vec3 extent = centroidBounds.max - centroidBounds.min;
    int axis = 0;
    if (extent.y > extent.x) {
        axis = 1;
    }
    if (extent.z > (axis == 0 ? extent.x : extent.y)) {
        axis = 2;
    }

    auto axisCoord = [axis](const Vec3& v) noexcept -> float {
        return axis == 0 ? v.x : (axis == 1 ? v.y : v.z);
    };

    const float splitPos = axisCoord(centroidBounds.center());
    const auto midIt = std::partition(
        m_triOrder.begin() + start,
        m_triOrder.begin() + start + count,
        [&](std::uint32_t tri) {
            const std::uint32_t i0 = mesh.indices[tri * 3 + 0];
            const std::uint32_t i1 = mesh.indices[tri * 3 + 1];
            const std::uint32_t i2 = mesh.indices[tri * 3 + 2];
            if (i0 >= vCount || i1 >= vCount || i2 >= vCount) {
                return false;
            }
            const Vec3 c = (mesh.vertices[i0] + mesh.vertices[i1] + mesh.vertices[i2]) * (1.0f / 3.0f);
            return axisCoord(c) < splitPos;
        });

    auto leftCount = static_cast<std::uint32_t>(midIt - (m_triOrder.begin() + start));
    if (leftCount == 0 || leftCount == count) {
        leftCount = count / 2;
    }

    const std::uint32_t leftChild = buildNode(mesh, start, leftCount);
    const std::uint32_t rightChild = buildNode(mesh, start + leftCount, count - leftCount);

    m_nodes[nodeIndex].leftFirst = leftChild;
    m_nodes[nodeIndex].rightChild = rightChild;
    m_nodes[nodeIndex].triCount = 0;
    return nodeIndex;
}

void MeshPicker::refit(const Mesh& mesh) {
    if (m_nodes.empty() || m_triOrder.size() != mesh.triangleCount()) {
        build(mesh);
        return;
    }
    refitNode(mesh, 0);
}

void MeshPicker::refitNode(const Mesh& mesh, std::uint32_t nodeIndex) {
    BvhNode& node = m_nodes[nodeIndex];
    node.bounds.reset();

    if (node.triCount > 0) {
        const std::size_t vCount = mesh.vertices.size();
        for (std::uint32_t i = 0; i < node.triCount; ++i) {
            const std::uint32_t tri = m_triOrder[node.leftFirst + i];
            const std::uint32_t i0 = mesh.indices[tri * 3 + 0];
            const std::uint32_t i1 = mesh.indices[tri * 3 + 1];
            const std::uint32_t i2 = mesh.indices[tri * 3 + 2];
            if (i0 < vCount && i1 < vCount && i2 < vCount) {
                node.bounds.expand(mesh.vertices[i0]);
                node.bounds.expand(mesh.vertices[i1]);
                node.bounds.expand(mesh.vertices[i2]);
            }
        }
        return;
    }

    const std::uint32_t leftIdx = node.leftFirst;
    const std::uint32_t rightIdx = node.rightChild;
    refitNode(mesh, leftIdx);
    refitNode(mesh, rightIdx);
    m_nodes[nodeIndex].bounds = m_nodes[leftIdx].bounds;
    if (m_nodes[rightIdx].bounds.valid) {
        m_nodes[nodeIndex].bounds.expand(m_nodes[rightIdx].bounds.min);
        m_nodes[nodeIndex].bounds.expand(m_nodes[rightIdx].bounds.max);
    }
}

std::optional<PickHit> MeshPicker::pick(const Mesh& mesh,
                                        const Vec3& rayOrigin,
                                        const Vec3& rayDir) const {
    if (m_nodes.empty() || mesh.empty() || !isFinite(rayOrigin) || !isFinite(rayDir)) {
        return std::nullopt;
    }

    const Vec3 dir = normalizedOrZero(rayDir);
    if (lengthSq(dir) < 0.5f) {
        return std::nullopt;
    }

    auto safeInv = [](float v) noexcept -> float {
        return std::abs(v) > 1e-8f ? (1.0f / v) : (v >= 0.0f ? 1e8f : -1e8f);
    };
    const Vec3 invDir{safeInv(dir.x), safeInv(dir.y), safeInv(dir.z)};

    float bestT = std::numeric_limits<float>::infinity();
    std::optional<PickHit> bestHit;
    const std::size_t vCount = mesh.vertices.size();

    // Linear scan over leaf nodes or stack traversal — let's use stack traversal once rightChild is stored!
    // (Will store rightChild in BvhNode below.)
    std::vector<std::uint32_t> stack;
    stack.reserve(64);
    stack.push_back(0);

    while (!stack.empty()) {
        const std::uint32_t idx = stack.back();
        stack.pop_back();
        const BvhNode& node = m_nodes[idx];
        if (!rayIntersectsAabb(rayOrigin, invDir, node.bounds, bestT)) {
            continue;
        }
        if (node.triCount > 0) {
            for (std::uint32_t i = 0; i < node.triCount; ++i) {
                const std::uint32_t tri = m_triOrder[node.leftFirst + i];
                const std::uint32_t i0 = mesh.indices[tri * 3 + 0];
                const std::uint32_t i1 = mesh.indices[tri * 3 + 1];
                const std::uint32_t i2 = mesh.indices[tri * 3 + 2];
                if (i0 >= vCount || i1 >= vCount || i2 >= vCount) {
                    continue;
                }
                float t = 0.0f;
                float u = 0.0f;
                float v = 0.0f;
                if (rayIntersectsTriangle(
                        rayOrigin, dir, mesh.vertices[i0], mesh.vertices[i1], mesh.vertices[i2], t, u, v) &&
                    t < bestT) {
                    bestT = t;
                    const float w = 1.0f - u - v;
                    Vec3 n{};
                    if (i0 < mesh.normals.size() && i1 < mesh.normals.size() && i2 < mesh.normals.size()) {
                        n = normalizedOrZero(mesh.normals[i0] * w + mesh.normals[i1] * u + mesh.normals[i2] * v);
                    }
                    if (lengthSq(n) < 0.5f) {
                        n = normalizedOrZero(cross(mesh.vertices[i1] - mesh.vertices[i0],
                                                   mesh.vertices[i2] - mesh.vertices[i0]));
                    }
                    if (dot(n, dir) > 0.0f) {
                        n = -n;
                    }
                    bestHit = PickHit{rayOrigin + dir * t, n, t, tri};
                }
            }
        } else {
            stack.push_back(node.leftFirst);
            stack.push_back(node.rightChild);
        }
    }

    return bestHit;
}

}  // namespace sculptforge
