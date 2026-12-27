#include "core/UVStudio.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <numeric>
#include <queue>
#include <unordered_map>

namespace sculptforge {
namespace {

struct EdgeRef {
    std::uint32_t a = 0;
    std::uint32_t b = 0;
    std::uint32_t triangle = 0;
};

std::uint64_t edgeKey(std::uint32_t a, std::uint32_t b) noexcept {
    const std::uint32_t lo = std::min(a, b);
    const std::uint32_t hi = std::max(a, b);
    return (static_cast<std::uint64_t>(lo) << 32u) | hi;
}

double triangleArea3(const Vec3& a, const Vec3& b, const Vec3& c) noexcept {
    return 0.5 * static_cast<double>(length(cross(b - a, c - a)));
}

double triangleAreaUv(const Vec2& a, const Vec2& b, const Vec2& c) noexcept {
    return 0.5 * std::abs(static_cast<double>((b.u - a.u) * (c.v - a.v) -
                                               (b.v - a.v) * (c.u - a.u)));
}

bool validTriangle(const Mesh& mesh, std::size_t triangle) noexcept {
    const std::size_t p = triangle * 3;
    return p + 2 < mesh.indices.size() && mesh.indices[p] < mesh.vertices.size() &&
           mesh.indices[p + 1] < mesh.vertices.size() && mesh.indices[p + 2] < mesh.vertices.size() &&
           mesh.uvs.size() == mesh.vertices.size();
}

bool sameUv(const Vec2& a, const Vec2& b, float tolerance) noexcept {
    return std::abs(a.u - b.u) <= tolerance && std::abs(a.v - b.v) <= tolerance;
}

struct PackItem {
    std::size_t island = 0;
    float width = 0.0f;
    float height = 0.0f;
    float localMinU = 0.0f;
    float localMinV = 0.0f;
    bool rotated = false;
    float x = 0.0f;
    float y = 0.0f;
};

bool shelfPlace(std::vector<PackItem>& items, float side, float pad, bool allowRotate) {
    float x = pad;
    float y = pad;
    float rowHeight = 0.0f;
    for (auto& item : items) {
        item.rotated = false;
        float w = item.width;
        float h = item.height;
        const float usable = side - pad;
        if (allowRotate && (x + w > usable) && (x + h <= usable) && (y + w <= usable)) {
            std::swap(w, h);
            item.rotated = true;
        }
        if (x + w > usable) {
            x = pad;
            y += rowHeight + pad;
            rowHeight = 0.0f;
            if (item.rotated) {
                std::swap(w, h);
                item.rotated = false;
            }
            if (allowRotate && x + w > usable && x + h <= usable && y + w <= usable) {
                std::swap(w, h);
                item.rotated = true;
            }
        }
        if (x + w > usable || y + h > usable) return false;
        item.x = x;
        item.y = y;
        x += w + pad;
        rowHeight = std::max(rowHeight, h);
    }
    return true;
}

}  // namespace

std::vector<UvIsland> findUvIslands(const Mesh& mesh, float tolerance) {
    std::vector<UvIsland> islands;
    if (mesh.empty() || mesh.uvs.size() != mesh.vertices.size()) return islands;
    tolerance = std::max(0.0f, tolerance);
    const std::size_t count = mesh.triangleCount();
    std::unordered_map<std::uint64_t, std::vector<EdgeRef>> edgeMap;
    edgeMap.reserve(count * 2u);
    for (std::size_t t = 0; t < count; ++t) {
        if (!validTriangle(mesh, t)) continue;
        const std::size_t p = t * 3;
        for (std::size_t e = 0; e < 3; ++e) {
            const std::uint32_t a = mesh.indices[p + e];
            const std::uint32_t b = mesh.indices[p + (e + 1) % 3];
            edgeMap[edgeKey(a, b)].push_back({a, b, static_cast<std::uint32_t>(t)});
        }
    }

    std::vector<std::vector<std::uint32_t>> neighbors(count);
    for (const auto& entry : edgeMap) {
        const auto& refs = entry.second;
        for (std::size_t i = 0; i < refs.size(); ++i) {
            for (std::size_t j = i + 1; j < refs.size(); ++j) {
                const auto& lhs = refs[i];
                const auto& rhs = refs[j];
                const bool aligned = sameUv(mesh.uvs[lhs.a], mesh.uvs[rhs.a], tolerance) &&
                                     sameUv(mesh.uvs[lhs.b], mesh.uvs[rhs.b], tolerance);
                const bool reversed = sameUv(mesh.uvs[lhs.a], mesh.uvs[rhs.b], tolerance) &&
                                      sameUv(mesh.uvs[lhs.b], mesh.uvs[rhs.a], tolerance);
                if (aligned || reversed) {
                    neighbors[lhs.triangle].push_back(rhs.triangle);
                    neighbors[rhs.triangle].push_back(lhs.triangle);
                }
            }
        }
    }

    std::vector<std::uint8_t> visited(count, 0u);
    for (std::size_t start = 0; start < count; ++start) {
        if (visited[start] || !validTriangle(mesh, start)) continue;
        UvIsland island;
        island.bounds.minU = island.bounds.minV = std::numeric_limits<float>::max();
        island.bounds.maxU = island.bounds.maxV = std::numeric_limits<float>::lowest();
        std::vector<std::uint32_t> stack{static_cast<std::uint32_t>(start)};
        visited[start] = 1u;
        while (!stack.empty()) {
            const std::uint32_t t = stack.back();
            stack.pop_back();
            island.triangles.push_back(t);
            const std::size_t p = static_cast<std::size_t>(t) * 3;
            const std::uint32_t ids[3] = {mesh.indices[p], mesh.indices[p + 1], mesh.indices[p + 2]};
            const Vec2 uv[3] = {mesh.uvs[ids[0]], mesh.uvs[ids[1]], mesh.uvs[ids[2]]};
            island.surfaceArea += triangleArea3(mesh.vertices[ids[0]], mesh.vertices[ids[1]], mesh.vertices[ids[2]]);
            island.uvArea += triangleAreaUv(uv[0], uv[1], uv[2]);
            for (int i = 0; i < 3; ++i) {
                island.bounds.minU = std::min(island.bounds.minU, uv[i].u);
                island.bounds.minV = std::min(island.bounds.minV, uv[i].v);
                island.bounds.maxU = std::max(island.bounds.maxU, uv[i].u);
                island.bounds.maxV = std::max(island.bounds.maxV, uv[i].v);
                island.vertices.push_back(ids[i]);
            }
            for (const auto nb : neighbors[t]) {
                if (!visited[nb]) { visited[nb] = 1u; stack.push_back(nb); }
            }
        }
        std::sort(island.triangles.begin(), island.triangles.end());
        std::sort(island.vertices.begin(), island.vertices.end());
        island.vertices.erase(std::unique(island.vertices.begin(), island.vertices.end()), island.vertices.end());
        islands.push_back(std::move(island));
    }
    return islands;
}

double measureTexelDensity(const Mesh& mesh, std::uint32_t textureResolution) {
    if (mesh.empty() || mesh.uvs.size() != mesh.vertices.size() || textureResolution == 0) return 0.0;
    double surface = 0.0;
    double uv = 0.0;
    for (std::size_t t = 0; t < mesh.triangleCount(); ++t) {
        if (!validTriangle(mesh, t)) continue;
        const std::size_t p = t * 3;
        const auto a = mesh.indices[p], b = mesh.indices[p + 1], c = mesh.indices[p + 2];
        surface += triangleArea3(mesh.vertices[a], mesh.vertices[b], mesh.vertices[c]);
        uv += triangleAreaUv(mesh.uvs[a], mesh.uvs[b], mesh.uvs[c]);
    }
    return surface > 1e-18 && uv > 1e-18
        ? std::sqrt(uv / surface) * static_cast<double>(textureResolution) : 0.0;
}

bool setTexelDensity(Mesh& mesh, double pixelsPerWorldUnit, std::uint32_t textureResolution) {
    if (mesh.uvs.size() != mesh.vertices.size() || !std::isfinite(pixelsPerWorldUnit) ||
        pixelsPerWorldUnit <= 0.0 || textureResolution == 0) return false;
    const double current = measureTexelDensity(mesh, textureResolution);
    if (current <= 0.0) return false;
    const float scale = static_cast<float>(pixelsPerWorldUnit / current);
    double cu = 0.0, cv = 0.0;
    for (const auto& uv : mesh.uvs) { cu += uv.u; cv += uv.v; }
    cu /= static_cast<double>(mesh.uvs.size());
    cv /= static_cast<double>(mesh.uvs.size());
    for (auto& uv : mesh.uvs) {
        uv.u = static_cast<float>(cu) + (uv.u - static_cast<float>(cu)) * scale;
        uv.v = static_cast<float>(cv) + (uv.v - static_cast<float>(cv)) * scale;
    }
    return true;
}

bool translateUvIsland(Mesh& mesh, std::size_t islandIndex, float deltaU, float deltaV) {
    auto islands = findUvIslands(mesh);
    if (islandIndex >= islands.size() || !std::isfinite(deltaU) || !std::isfinite(deltaV)) return false;
    for (const auto v : islands[islandIndex].vertices) { mesh.uvs[v].u += deltaU; mesh.uvs[v].v += deltaV; }
    return true;
}

bool scaleUvIsland(Mesh& mesh, std::size_t islandIndex, float scale, float pivotU, float pivotV) {
    auto islands = findUvIslands(mesh);
    if (islandIndex >= islands.size() || !std::isfinite(scale) || scale <= 0.0f) return false;
    for (const auto v : islands[islandIndex].vertices) {
        mesh.uvs[v].u = pivotU + (mesh.uvs[v].u - pivotU) * scale;
        mesh.uvs[v].v = pivotV + (mesh.uvs[v].v - pivotV) * scale;
    }
    return true;
}

bool rotateUvIsland(Mesh& mesh, std::size_t islandIndex, float radians, float pivotU, float pivotV) {
    auto islands = findUvIslands(mesh);
    if (islandIndex >= islands.size() || !std::isfinite(radians)) return false;
    const float c = std::cos(radians), s = std::sin(radians);
    for (const auto v : islands[islandIndex].vertices) {
        const float x = mesh.uvs[v].u - pivotU;
        const float y = mesh.uvs[v].v - pivotV;
        mesh.uvs[v] = Vec2{pivotU + c * x - s * y, pivotV + s * x + c * y};
    }
    return true;
}

bool packUvIslands(Mesh& mesh, const UvPackOptions& options) {
    if (mesh.empty() || mesh.uvs.size() != mesh.vertices.size()) return false;
    auto islands = findUvIslands(mesh);
    if (islands.empty()) return false;
    const float side = 1.0f;
    const float pad = std::clamp(static_cast<float>(options.paddingPixels) /
                                 static_cast<float>(std::max(1u, options.textureResolution)), 0.0001f, 0.15f);
    std::vector<PackItem> base;
    base.reserve(islands.size());
    double weightedArea = 0.0;
    for (std::size_t i = 0; i < islands.size(); ++i) {
        const auto& island = islands[i];
        if (island.surfaceArea <= 1e-18 || island.uvArea <= 1e-18) return false;
        const float w = std::max(island.bounds.width(), 1e-7f);
        const float h = std::max(island.bounds.height(), 1e-7f);
        const double factor = std::sqrt(island.surfaceArea / island.uvArea);
        PackItem item;
        item.island = i;
        item.width = w * static_cast<float>(factor);
        item.height = h * static_cast<float>(factor);
        item.localMinU = island.bounds.minU;
        item.localMinV = island.bounds.minV;
        base.push_back(item);
        weightedArea += static_cast<double>(item.width) * item.height;
    }
    if (weightedArea <= 0.0) return false;

    // Start at the largest overall scale that should fit; binary search the deterministic shelf layout.
    const float usable = 1.0f - 2.0f * pad;
    float lo = 0.0f, hi = static_cast<float>(std::sqrt((usable * usable) / weightedArea) * 1.5);
    std::vector<PackItem> best;
    for (int pass = 0; pass < 36; ++pass) {
        const float scale = (lo + hi) * 0.5f;
        auto items = base;
        for (auto& item : items) { item.width *= scale; item.height *= scale; }
        std::stable_sort(items.begin(), items.end(), [](const PackItem& a, const PackItem& b) {
            const float aa = std::max(a.width, a.height), bb = std::max(b.width, b.height);
            if (aa != bb) return aa > bb;
            return a.island < b.island;
        });
        if (shelfPlace(items, side, pad, options.allowQuarterTurn)) { lo = scale; best = std::move(items); }
        else hi = scale;
    }
    if (best.empty()) return false;

    // Restore a stable island lookup because the packed list is area-sorted.
    for (const auto& item : best) {
        const auto& island = islands[item.island];
        const float srcW = std::max(island.bounds.width(), 1e-7f);
        const float srcH = std::max(island.bounds.height(), 1e-7f);
        const float chartScale = item.width / srcW;
        for (const auto v : island.vertices) {
            const float u = mesh.uvs[v].u - island.bounds.minU;
            const float vv = mesh.uvs[v].v - island.bounds.minV;
            if (item.rotated) {
                mesh.uvs[v] = Vec2{item.x + (srcH - vv) * chartScale,
                                   item.y + u * chartScale};
            } else {
                mesh.uvs[v] = Vec2{item.x + u * chartScale,
                                   item.y + vv * chartScale};
            }
        }
    }
    return true;
}

bool packUvIslandsByUdim(Mesh& mesh, const UvPackOptions& options) {
    if (mesh.empty() || mesh.uvs.size() != mesh.vertices.size()) return false;
    const auto islands = findUvIslands(mesh);
    if (islands.empty()) return false;
    struct TileIsland { std::size_t island; int u; int v; };
    std::map<std::pair<int, int>, std::vector<TileIsland>> tiles;
    for (std::size_t i = 0; i < islands.size(); ++i) {
        const auto& b = islands[i].bounds;
        const int u = static_cast<int>(std::floor((b.minU + b.maxU) * 0.5f));
        const int v = static_cast<int>(std::floor((b.minV + b.maxV) * 0.5f));
        tiles[{u, v}].push_back({i, u, v});
    }
    const float pad = std::clamp(static_cast<float>(options.paddingPixels) /
                                 static_cast<float>(std::max(1u, options.textureResolution)), 0.0001f, 0.15f);
    const float usable = 1.0f - 2.0f * pad;
    auto packedMesh = mesh;
    for (const auto& [tile, members] : tiles) {
        std::vector<PackItem> base;
        double area = 0.0;
        for (const TileIsland& member : members) {
            const auto& island = islands[member.island];
            if (island.surfaceArea <= 1e-18 || island.uvArea <= 1e-18) return false;
            const float density = static_cast<float>(std::sqrt(island.surfaceArea / island.uvArea));
            PackItem item;
            item.island = member.island;
            item.localMinU = island.bounds.minU;
            item.localMinV = island.bounds.minV;
            item.width = std::max(island.bounds.width(), 1e-7f) * density;
            item.height = std::max(island.bounds.height(), 1e-7f) * density;
            area += static_cast<double>(item.width) * item.height;
            base.push_back(item);
        }
        if (area <= 0.0) return false;
        float lo = 0.0f, hi = static_cast<float>(std::sqrt((usable * usable) / area) * 1.5);
        std::vector<PackItem> best;
        for (int pass = 0; pass < 36; ++pass) {
            const float scale = (lo + hi) * 0.5f;
            auto candidate = base;
            for (auto& item : candidate) { item.width *= scale; item.height *= scale; }
            std::stable_sort(candidate.begin(), candidate.end(), [](const PackItem& a, const PackItem& b) {
                const float aa = std::max(a.width, a.height), bb = std::max(b.width, b.height);
                return aa == bb ? a.island < b.island : aa > bb;
            });
            if (shelfPlace(candidate, 1.0f, pad, options.allowQuarterTurn)) { lo = scale; best = std::move(candidate); }
            else hi = scale;
        }
        if (best.empty()) return false;
        for (const PackItem& item : best) {
            const auto& island = islands[item.island];
            const float srcW = std::max(island.bounds.width(), 1e-7f);
            const float srcH = std::max(island.bounds.height(), 1e-7f);
            const float chartScale = item.width / srcW;
            for (const auto vertex : island.vertices) {
                const float u = mesh.uvs[vertex].u - island.bounds.minU;
                const float vv = mesh.uvs[vertex].v - island.bounds.minV;
                const Vec2 local = item.rotated
                    ? Vec2{item.x + (srcH - vv) * chartScale, item.y + u * chartScale}
                    : Vec2{item.x + u * chartScale, item.y + vv * chartScale};
                packedMesh.uvs[vertex] = {local.u + static_cast<float>(tile.first), local.v + static_cast<float>(tile.second)};
            }
        }
    }
    mesh.uvs = std::move(packedMesh.uvs);
    return true;
}

std::size_t cutUvSeamsByAngle(Mesh& mesh, float angleDegrees) {
    if (mesh.empty() || !std::isfinite(angleDegrees) || mesh.indices.size() % 3 != 0 ||
        std::any_of(mesh.indices.begin(), mesh.indices.end(),
                    [&](auto index) { return index >= mesh.vertexCount(); })) return 0;
    rebuildDerivedData(mesh);
    const float threshold = std::cos(std::clamp(angleDegrees, 1.0f, 179.0f) *
                                     3.14159265359f / 180.0f);
    std::vector<Vec3> faceNormals(mesh.triangleCount());
    std::unordered_map<std::uint64_t, std::vector<std::uint32_t>> edges;
    for (std::uint32_t t = 0; t < mesh.triangleCount(); ++t) {
        const auto offset = static_cast<std::size_t>(t) * 3u;
        const auto& origin = mesh.vertices[mesh.indices[offset]];
        faceNormals[t] = normalizedOrZero(cross(mesh.vertices[mesh.indices[offset + 1]] - origin,
                                                mesh.vertices[mesh.indices[offset + 2]] - origin));
        for (std::size_t e = 0; e < 3; ++e) {
            const auto a = mesh.indices[offset + e];
            const auto b = mesh.indices[offset + (e + 1u) % 3u];
            edges[edgeKey(a, b)].push_back(t);
        }
    }
    std::vector<std::vector<std::uint32_t>> neighbors(mesh.triangleCount());
    std::size_t cuts = 0;
    for (const auto& [key, refs] : edges) {
        (void)key;
        if (refs.size() != 2) continue;
        const auto& a = refs[0];
        const auto& b = refs[1];
        if (lengthSq(faceNormals[a]) > 0 && lengthSq(faceNormals[b]) > 0 &&
            dot(faceNormals[a], faceNormals[b]) < threshold) {
            ++cuts;
        } else {
            neighbors[a].push_back(b);
            neighbors[b].push_back(a);
        }
    }
    if (cuts == 0) return 0;

    std::vector<std::uint32_t> component(mesh.triangleCount(), UINT32_MAX);
    std::uint32_t componentCount = 0;
    for (std::uint32_t start = 0; start < mesh.triangleCount(); ++start) {
        if (component[start] != UINT32_MAX) continue;
        std::queue<std::uint32_t> queue;
        queue.push(start);
        component[start] = componentCount;
        while (!queue.empty()) {
            const auto t = queue.front();
            queue.pop();
            for (const auto next : neighbors[t]) {
                if (component[next] == UINT32_MAX) {
                    component[next] = componentCount;
                    queue.push(next);
                }
            }
        }
        ++componentCount;
    }

    const auto originalIndices = mesh.indices;
    const auto originalVertexCount = mesh.vertexCount();
    const bool hasColors = mesh.colors.size() == originalVertexCount;
    const bool hasMasks = mesh.masks.size() == originalVertexCount;
    const bool hasUvs = mesh.uvs.size() == originalVertexCount;
    std::unordered_map<std::uint64_t, std::uint32_t> remapped;
    remapped.reserve(originalIndices.size());
    std::vector<bool> claimed(originalVertexCount, false);
    for (std::uint32_t t = 0; t < mesh.triangleCount(); ++t) {
        for (std::size_t corner = 0; corner < 3; ++corner) {
            const auto offset = static_cast<std::size_t>(t) * 3u + corner;
            const auto oldIndex = originalIndices[offset];
            const auto key = (static_cast<std::uint64_t>(component[t]) << 32u) | oldIndex;
            auto [it, inserted] = remapped.try_emplace(key, oldIndex);
            if (inserted && !claimed[oldIndex]) {
                claimed[oldIndex] = true;
            } else if (inserted) {
                it->second = static_cast<std::uint32_t>(mesh.vertices.size());
                mesh.vertices.push_back(mesh.vertices[oldIndex]);
                mesh.normals.push_back(mesh.normals[oldIndex]);
                if (hasColors)
                    mesh.colors.push_back(mesh.colors[oldIndex]);
                if (hasMasks) mesh.masks.push_back(mesh.masks[oldIndex]);
                if (hasUvs) mesh.uvs.push_back(mesh.uvs[oldIndex]);
            }
            mesh.indices[offset] = it->second;
        }
    }
    rebuildDerivedData(mesh);
    return cuts;
}

bool moveUvIslandToUdim(Mesh& mesh, std::size_t islandIndex, std::uint32_t udim) {
    if (udim < 1001 || udim > 1100) return false;
    const auto islands = findUvIslands(mesh);
    if (islandIndex >= islands.size()) return false;
    const auto tile = udim - 1001u;
    const float targetU = static_cast<float>(tile % 10u);
    const float targetV = static_cast<float>(tile / 10u);
    const float sourceU = std::floor(islands[islandIndex].bounds.minU);
    const float sourceV = std::floor(islands[islandIndex].bounds.minV);
    for (const auto vertex : islands[islandIndex].vertices) {
        mesh.uvs[vertex].u += targetU - sourceU;
        mesh.uvs[vertex].v += targetV - sourceV;
    }
    return true;
}

}  // namespace sculptforge
