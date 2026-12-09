#include "core/UvUnwrap.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <unordered_map>

namespace sculptforge {

namespace {

int dominantAxisGroup(const Vec3& faceNormal) noexcept {
    const float ax = std::abs(faceNormal.x);
    const float ay = std::abs(faceNormal.y);
    const float az = std::abs(faceNormal.z);
    if (ax >= ay && ax >= az) {
        return faceNormal.x >= 0.0f ? 0 : 1;  // +X, -X
    }
    if (ay >= ax && ay >= az) {
        return faceNormal.y >= 0.0f ? 2 : 3;  // +Y, -Y
    }
    return faceNormal.z >= 0.0f ? 4 : 5;  // +Z, -Z
}

Vec2 projectToTile(const Vec3& p, const Aabb& bounds, int group) noexcept {
    const Vec3 extent = bounds.max - bounds.min;
    const float sx = std::max(extent.x, 1e-5f);
    const float sy = std::max(extent.y, 1e-5f);
    const float sz = std::max(extent.z, 1e-5f);

    const float nx = std::clamp((p.x - bounds.min.x) / sx, 0.0f, 1.0f);
    const float ny = std::clamp((p.y - bounds.min.y) / sy, 0.0f, 1.0f);
    const float nz = std::clamp((p.z - bounds.min.z) / sz, 0.0f, 1.0f);

    float localU = 0.0f;
    float localV = 0.0f;
    switch (group) {
        case 0: localU = 1.0f - nz; localV = ny; break;  // +X
        case 1: localU = nz;        localV = ny; break;  // -X
        case 2: localU = nx;        localV = 1.0f - nz; break;  // +Y
        case 3: localU = nx;        localV = nz; break;  // -Y
        case 4: localU = nx;        localV = ny; break;  // +Z
        default: localU = 1.0f - nx; localV = ny; break; // -Z
    }

    // 3 columns x 2 rows atlas with 4% margin per tile to prevent seam bleeding.
    const int col = group % 3;
    const int row = group / 3;
    constexpr float kMargin = 0.04f;
    constexpr float kInner = 1.0f - 2.0f * kMargin;
    const float u = (static_cast<float>(col) + kMargin + localU * kInner) / 3.0f;
    const float v = (static_cast<float>(row) + kMargin + localV * kInner) / 2.0f;
    return Vec2{std::clamp(u, 0.0f, 1.0f), std::clamp(v, 0.0f, 1.0f)};
}

}  // namespace

Mesh unwrapMeshBoxAtlas(const Mesh& input) {
    if (input.empty()) {
        return input;
    }

    Aabb bounds = input.bounds;
    if (!bounds.valid) {
        for (const Vec3& v : input.vertices) {
            bounds.expand(v);
        }
    }

    Mesh out;
    const std::size_t vCount = input.vertices.size();
    const std::size_t triCount = input.triangleCount();
    out.indices.reserve(input.indices.size());

    // Key = (originalVertexIndex << 3) | group
    std::unordered_map<std::uint64_t, std::uint32_t> seamMap;
    seamMap.reserve(vCount * 2u);

    auto getOrCreate = [&](std::uint32_t origIdx, int group) -> std::uint32_t {
        const std::uint64_t key = (static_cast<std::uint64_t>(origIdx) << 3u) | static_cast<std::uint64_t>(group);
        if (const auto it = seamMap.find(key); it != seamMap.end()) {
            return it->second;
        }
        const auto newIdx = static_cast<std::uint32_t>(out.vertices.size());
        out.vertices.push_back(input.vertices[origIdx]);
        out.colors.push_back(origIdx < input.colors.size() ? input.colors[origIdx] : Mesh::kDefaultClayColor);
        out.masks.push_back(origIdx < input.masks.size() ? input.masks[origIdx] : 0.0f);
        out.uvs.push_back(projectToTile(input.vertices[origIdx], bounds, group));
        seamMap.emplace(key, newIdx);
        return newIdx;
    };

    for (std::size_t t = 0; t < triCount; ++t) {
        const std::uint32_t i0 = input.indices[t * 3 + 0];
        const std::uint32_t i1 = input.indices[t * 3 + 1];
        const std::uint32_t i2 = input.indices[t * 3 + 2];
        if (i0 >= vCount || i1 >= vCount || i2 >= vCount) {
            continue;
        }
        const Vec3 fn = cross(input.vertices[i1] - input.vertices[i0],
                              input.vertices[i2] - input.vertices[i0]);
        const int group = dominantAxisGroup(fn);
        out.indices.push_back(getOrCreate(i0, group));
        out.indices.push_back(getOrCreate(i1, group));
        out.indices.push_back(getOrCreate(i2, group));
    }

    rebuildDerivedData(out);
    return out;
}

TextureImage bakeVertexColorToTexture(const Mesh& mesh,
                                      std::uint32_t width,
                                      std::uint32_t height,
                                      std::int32_t tileU,
                                      std::int32_t tileV) {
    TextureImage img;
    if (mesh.empty() || mesh.uvs.size() != mesh.vertices.size()) {
        return img;
    }

    img.width = std::clamp(width, 64u, 4096u);
    img.height = std::clamp(height, 64u, 4096u);
    const std::size_t pixelCount = static_cast<std::size_t>(img.width) * img.height;
    img.rgba.assign(pixelCount * 4u, 0u);
    std::vector<std::uint8_t> covered(pixelCount, 0u);

    // Initialize uncovered pixels to neutral clay background.
    for (std::size_t i = 0; i < pixelCount; ++i) {
        img.rgba[i * 4 + 0] = static_cast<std::uint8_t>(Mesh::kDefaultClayColor.x * 255.0f + 0.5f);
        img.rgba[i * 4 + 1] = static_cast<std::uint8_t>(Mesh::kDefaultClayColor.y * 255.0f + 0.5f);
        img.rgba[i * 4 + 2] = static_cast<std::uint8_t>(Mesh::kDefaultClayColor.z * 255.0f + 0.5f);
        img.rgba[i * 4 + 3] = 255u;
    }

    const float fw = static_cast<float>(img.width - 1);
    const float fh = static_cast<float>(img.height - 1);
    const std::size_t triCount = mesh.triangleCount();
    const std::size_t vCount = mesh.vertices.size();

    auto edgeFn = [](float ax, float ay, float bx, float by, float cx, float cy) noexcept -> float {
        return (cx - ax) * (by - ay) - (cy - ay) * (bx - ax);
    };

    for (std::size_t t = 0; t < triCount; ++t) {
        const std::uint32_t i0 = mesh.indices[t * 3 + 0];
        const std::uint32_t i1 = mesh.indices[t * 3 + 1];
        const std::uint32_t i2 = mesh.indices[t * 3 + 2];
        if (i0 >= vCount || i1 >= vCount || i2 >= vCount) {
            continue;
        }

        const float x0 = mesh.uvs[i0].u * fw;
        const float y0 = (1.0f - mesh.uvs[i0].v) * fh;
        const float x1 = mesh.uvs[i1].u * fw;
        const float y1 = (1.0f - mesh.uvs[i1].v) * fh;
        const float x2 = mesh.uvs[i2].u * fw;
        const float y2 = (1.0f - mesh.uvs[i2].v) * fh;

        const float centerU = (mesh.uvs[i0].u + mesh.uvs[i1].u + mesh.uvs[i2].u) / 3.0f;
        const float centerV = (mesh.uvs[i0].v + mesh.uvs[i1].v + mesh.uvs[i2].v) / 3.0f;
        if (static_cast<std::int32_t>(std::floor(centerU)) != tileU ||
            static_cast<std::int32_t>(std::floor(centerV)) != tileV) {
            continue;
        }
        const float xOffset = static_cast<float>(tileU) * fw;
        const float yOffset = static_cast<float>(tileV) * fh;
        const float localX0 = x0 - xOffset, localX1 = x1 - xOffset, localX2 = x2 - xOffset;
        const float localY0 = y0 + yOffset, localY1 = y1 + yOffset, localY2 = y2 + yOffset;

        const float area = edgeFn(localX0, localY0, localX1, localY1, localX2, localY2);
        if (std::abs(area) < 1e-6f) {
            continue;
        }
        const float invArea = 1.0f / area;

        const int minX = std::max(0, static_cast<int>(std::floor(std::min({localX0, localX1, localX2}))));
        const int maxX = std::min(static_cast<int>(img.width) - 1, static_cast<int>(std::ceil(std::max({localX0, localX1, localX2}))));
        const int minY = std::max(0, static_cast<int>(std::floor(std::min({localY0, localY1, localY2}))));
        const int maxY = std::min(static_cast<int>(img.height) - 1, static_cast<int>(std::ceil(std::max({localY0, localY1, localY2}))));

        const Vec3 c0 = (i0 < mesh.colors.size()) ? mesh.colors[i0] : Mesh::kDefaultClayColor;
        const Vec3 c1 = (i1 < mesh.colors.size()) ? mesh.colors[i1] : Mesh::kDefaultClayColor;
        const Vec3 c2 = (i2 < mesh.colors.size()) ? mesh.colors[i2] : Mesh::kDefaultClayColor;

        for (int py = minY; py <= maxY; ++py) {
            const float fy = static_cast<float>(py) + 0.5f;
            for (int px = minX; px <= maxX; ++px) {
                const float fx = static_cast<float>(px) + 0.5f;
                const float w0 = edgeFn(localX1, localY1, localX2, localY2, fx, fy) * invArea;
                const float w1 = edgeFn(localX2, localY2, localX0, localY0, fx, fy) * invArea;
                const float w2 = edgeFn(localX0, localY0, localX1, localY1, fx, fy) * invArea;
                if (w0 >= -1e-4f && w1 >= -1e-4f && w2 >= -1e-4f) {
                    const Vec3 col = c0 * std::max(0.0f, w0) + c1 * std::max(0.0f, w1) + c2 * std::max(0.0f, w2);
                    const std::size_t pIdx = static_cast<std::size_t>(py) * img.width + static_cast<std::size_t>(px);
                    img.rgba[pIdx * 4 + 0] = static_cast<std::uint8_t>(std::clamp(col.x, 0.0f, 1.0f) * 255.0f + 0.5f);
                    img.rgba[pIdx * 4 + 1] = static_cast<std::uint8_t>(std::clamp(col.y, 0.0f, 1.0f) * 255.0f + 0.5f);
                    img.rgba[pIdx * 4 + 2] = static_cast<std::uint8_t>(std::clamp(col.z, 0.0f, 1.0f) * 255.0f + 0.5f);
                    img.rgba[pIdx * 4 + 3] = 255u;
                    covered[pIdx] = 1u;
                }
            }
        }
    }

    // 4-pass edge dilation to eliminate dark seam borders.
    for (int pass = 0; pass < 4; ++pass) {
        std::vector<std::uint8_t> nextCovered = covered;
        std::vector<std::uint8_t> nextRgba = img.rgba;
        constexpr int dx[4] = {-1, 1, 0, 0};
        constexpr int dy[4] = {0, 0, -1, 1};

        for (std::uint32_t y = 0; y < img.height; ++y) {
            for (std::uint32_t x = 0; x < img.width; ++x) {
                const std::size_t idx = static_cast<std::size_t>(y) * img.width + x;
                if (covered[idx]) {
                    continue;
                }
                int rSum = 0, gSum = 0, bSum = 0, count = 0;
                for (int d = 0; d < 4; ++d) {
                    const int nx = static_cast<int>(x) + dx[d];
                    const int ny = static_cast<int>(y) + dy[d];
                    if (nx >= 0 && nx < static_cast<int>(img.width) &&
                        ny >= 0 && ny < static_cast<int>(img.height)) {
                        const std::size_t nIdx = static_cast<std::size_t>(ny) * img.width + static_cast<std::size_t>(nx);
                        if (covered[nIdx]) {
                            rSum += img.rgba[nIdx * 4 + 0];
                            gSum += img.rgba[nIdx * 4 + 1];
                            bSum += img.rgba[nIdx * 4 + 2];
                            ++count;
                        }
                    }
                }
                if (count > 0) {
                    nextRgba[idx * 4 + 0] = static_cast<std::uint8_t>(rSum / count);
                    nextRgba[idx * 4 + 1] = static_cast<std::uint8_t>(gSum / count);
                    nextRgba[idx * 4 + 2] = static_cast<std::uint8_t>(bSum / count);
                    nextRgba[idx * 4 + 3] = 255u;
                    nextCovered[idx] = 1u;
                }
            }
        }
        covered = std::move(nextCovered);
        img.rgba = std::move(nextRgba);
    }

    return img;
}

}  // namespace sculptforge
