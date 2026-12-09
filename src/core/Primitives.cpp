#include "core/Primitives.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <unordered_map>
#include <vector>

namespace sculptforge {

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 2.0f * kPi;

Vec3 catmullRom(const Vec3& p0, const Vec3& p1, const Vec3& p2, const Vec3& p3, float t) noexcept {
    const float t2 = t * t;
    const float t3 = t2 * t;
    return 0.5f * ((2.0f * p1) +
                   (-p0 + p2) * t +
                   (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 +
                   (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
}

void buildOrthonormalBasis(const Vec3& dir, Vec3& outU, Vec3& outV) noexcept {
    const Vec3 up = (std::abs(dir.y) < 0.98f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
    outU = normalizedOrZero(cross(up, dir));
    outV = normalizedOrZero(cross(dir, outU));
}

void appendOrientedStamp(Mesh& target,
                         const Mesh& stamp,
                         const Vec3& position,
                         const Vec3& normal,
                         float scale) {
    if (stamp.empty() || !isFinite(position) || !isFinite(normal) || !std::isfinite(scale) || scale <= 1e-5f) {
        return;
    }
    const Vec3 upAxis = normalizedOrZero(normal);
    if (lengthSq(upAxis) < 0.5f) {
        return;
    }
    Vec3 rightAxis{};
    Vec3 forwardAxis{};
    buildOrthonormalBasis(upAxis, rightAxis, forwardAxis);

    ensureAttributes(target);
    const auto baseVertex = static_cast<std::uint32_t>(target.vertices.size());
    target.vertices.reserve(baseVertex + stamp.vertices.size());
    target.colors.reserve(baseVertex + stamp.vertices.size());
    target.masks.reserve(baseVertex + stamp.vertices.size());

    for (std::size_t i = 0; i < stamp.vertices.size(); ++i) {
        const Vec3& p = stamp.vertices[i];
        const Vec3 worldP =
            position + (rightAxis * p.x + upAxis * p.y + forwardAxis * p.z) * scale;
        target.vertices.push_back(worldP);
        target.colors.push_back(i < stamp.colors.size() ? stamp.colors[i] : Mesh::kDefaultClayColor);
        target.masks.push_back(0.0f);
    }

    target.indices.reserve(target.indices.size() + stamp.indices.size());
    for (const std::uint32_t idx : stamp.indices) {
        target.indices.push_back(baseVertex + idx);
    }
}

}  // namespace

Mesh makeBox(float width, float height, float depth, std::uint32_t segments) {
    const std::uint32_t n = std::clamp(segments, 1u, 64u);
    const float hx = std::max(0.05f, width * 0.5f);
    const float hy = std::max(0.05f, height * 0.5f);
    const float hz = std::max(0.05f, depth * 0.5f);
    const int nInt = static_cast<int>(n);

    struct Key {
        int x, y, z;
        bool operator==(const Key&) const noexcept = default;
    };
    struct KeyHash {
        std::size_t operator()(const Key& k) const noexcept {
            return static_cast<std::size_t>(k.x + 1000) * 73856093u ^
                   static_cast<std::size_t>(k.y + 1000) * 19349663u ^
                   static_cast<std::size_t>(k.z + 1000) * 83492791u;
        }
    };

    Mesh mesh;
    std::unordered_map<Key, std::uint32_t, KeyHash> map;
    auto getVert = [&](int lx, int ly, int lz) -> std::uint32_t {
        const Key k{lx, ly, lz};
        if (const auto it = map.find(k); it != map.end()) {
            return it->second;
        }
        const Vec3 p{
            (static_cast<float>(lx) / static_cast<float>(nInt)) * hx,
            (static_cast<float>(ly) / static_cast<float>(nInt)) * hy,
            (static_cast<float>(lz) / static_cast<float>(nInt)) * hz,
        };
        const auto idx = static_cast<std::uint32_t>(mesh.vertices.size());
        mesh.vertices.push_back(p);
        map.emplace(k, idx);
        return idx;
    };

    struct FaceSpec { int normal[3]; int u[3]; int v[3]; };
    constexpr std::array<FaceSpec, 6> kFaces{{
        {{1, 0, 0}, {0, 0, -1}, {0, 1, 0}},
        {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}},
        {{0, 1, 0}, {1, 0, 0}, {0, 0, -1}},
        {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}},
        {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}},
        {{0, 0, -1}, {-1, 0, 0}, {0, 1, 0}},
    }};

    for (const FaceSpec& f : kFaces) {
        auto gv = [&](int iu, int iv) {
            const int su = -nInt + 2 * iu;
            const int sv = -nInt + 2 * iv;
            return getVert(f.normal[0] * nInt + f.u[0] * su + f.v[0] * sv,
                           f.normal[1] * nInt + f.u[1] * su + f.v[1] * sv,
                           f.normal[2] * nInt + f.u[2] * su + f.v[2] * sv);
        };
        for (int iv = 0; iv < nInt; ++iv) {
            for (int iu = 0; iu < nInt; ++iu) {
                const std::uint32_t v00 = gv(iu, iv);
                const std::uint32_t v10 = gv(iu + 1, iv);
                const std::uint32_t v11 = gv(iu + 1, iv + 1);
                const std::uint32_t v01 = gv(iu, iv + 1);
                mesh.indices.push_back(v00); mesh.indices.push_back(v10); mesh.indices.push_back(v11);
                mesh.indices.push_back(v00); mesh.indices.push_back(v11); mesh.indices.push_back(v01);
            }
        }
    }

    rebuildDerivedData(mesh);
    return mesh;
}

Mesh makeCylinder(float radius, float height, std::uint32_t radialSegments, std::uint32_t heightSegments) {
    const float r = std::max(0.05f, radius);
    const float halfH = std::max(0.05f, height * 0.5f);
    const std::uint32_t radSeg = std::clamp(radialSegments, 6u, 128u);
    const std::uint32_t hSeg = std::clamp(heightSegments, 1u, 64u);

    Mesh mesh;
    for (std::uint32_t y = 0; y <= hSeg; ++y) {
        const float v = static_cast<float>(y) / static_cast<float>(hSeg);
        const float py = -halfH + v * (2.0f * halfH);
        for (std::uint32_t s = 0; s < radSeg; ++s) {
            const float ang = (static_cast<float>(s) / static_cast<float>(radSeg)) * kTwoPi;
            mesh.vertices.push_back(Vec3{r * std::cos(ang), py, r * std::sin(ang)});
        }
    }

    for (std::uint32_t y = 0; y < hSeg; ++y) {
        for (std::uint32_t s = 0; s < radSeg; ++s) {
            const std::uint32_t sn = (s + 1) % radSeg;
            const std::uint32_t a = y * radSeg + s;
            const std::uint32_t b = y * radSeg + sn;
            const std::uint32_t c = (y + 1) * radSeg + sn;
            const std::uint32_t d = (y + 1) * radSeg + s;
            mesh.indices.push_back(a); mesh.indices.push_back(c); mesh.indices.push_back(b);
            mesh.indices.push_back(a); mesh.indices.push_back(d); mesh.indices.push_back(c);
        }
    }

    // Bottom & top caps
    const auto botCenter = static_cast<std::uint32_t>(mesh.vertices.size());
    mesh.vertices.push_back(Vec3{0.0f, -halfH, 0.0f});
    const auto topCenter = static_cast<std::uint32_t>(mesh.vertices.size());
    mesh.vertices.push_back(Vec3{0.0f, halfH, 0.0f});
    const std::uint32_t topRing = hSeg * radSeg;

    for (std::uint32_t s = 0; s < radSeg; ++s) {
        const std::uint32_t sn = (s + 1) % radSeg;
        mesh.indices.push_back(botCenter); mesh.indices.push_back(s); mesh.indices.push_back(sn);
        mesh.indices.push_back(topCenter); mesh.indices.push_back(topRing + sn); mesh.indices.push_back(topRing + s);
    }

    rebuildDerivedData(mesh);
    return mesh;
}

Mesh makeTorus(float majorRadius, float minorRadius, std::uint32_t majorSegments, std::uint32_t minorSegments) {
    const float R = std::max(0.1f, majorRadius);
    const float r = std::clamp(minorRadius, 0.02f, R * 0.9f);
    const std::uint32_t uSeg = std::clamp(majorSegments, 8u, 128u);
    const std::uint32_t vSeg = std::clamp(minorSegments, 6u, 64u);

    Mesh mesh;
    mesh.vertices.reserve(static_cast<std::size_t>(uSeg) * vSeg);
    for (std::uint32_t u = 0; u < uSeg; ++u) {
        const float theta = (static_cast<float>(u) / static_cast<float>(uSeg)) * kTwoPi;
        const float ct = std::cos(theta);
        const float st = std::sin(theta);
        for (std::uint32_t v = 0; v < vSeg; ++v) {
            const float phi = (static_cast<float>(v) / static_cast<float>(vSeg)) * kTwoPi;
            const float cp = std::cos(phi);
            const float sp = std::sin(phi);
            const float rad = R + r * cp;
            mesh.vertices.push_back(Vec3{rad * ct, r * sp, rad * st});
        }
    }

    for (std::uint32_t u = 0; u < uSeg; ++u) {
        const std::uint32_t un = (u + 1) % uSeg;
        for (std::uint32_t v = 0; v < vSeg; ++v) {
            const std::uint32_t vn = (v + 1) % vSeg;
            const std::uint32_t a = u * vSeg + v;
            const std::uint32_t b = un * vSeg + v;
            const std::uint32_t c = un * vSeg + vn;
            const std::uint32_t d = u * vSeg + vn;
            mesh.indices.push_back(a); mesh.indices.push_back(c); mesh.indices.push_back(b);
            mesh.indices.push_back(a); mesh.indices.push_back(d); mesh.indices.push_back(c);
        }
    }

    rebuildDerivedData(mesh);
    return mesh;
}

Mesh makeCone(float radius, float height, std::uint32_t radialSegments, std::uint32_t heightSegments) {
    const float r = std::max(0.05f, radius);
    const float halfH = std::max(0.05f, height * 0.5f);
    const std::uint32_t radSeg = std::clamp(radialSegments, 6u, 128u);
    const std::uint32_t hSeg = std::clamp(heightSegments, 1u, 64u);

    Mesh mesh;
    for (std::uint32_t y = 0; y < hSeg; ++y) {
        const float t = static_cast<float>(y) / static_cast<float>(hSeg);
        const float curR = r * (1.0f - t);
        const float py = -halfH + t * (2.0f * halfH);
        for (std::uint32_t s = 0; s < radSeg; ++s) {
            const float ang = (static_cast<float>(s) / static_cast<float>(radSeg)) * kTwoPi;
            mesh.vertices.push_back(Vec3{curR * std::cos(ang), py, curR * std::sin(ang)});
        }
    }
    const auto apexIdx = static_cast<std::uint32_t>(mesh.vertices.size());
    mesh.vertices.push_back(Vec3{0.0f, halfH, 0.0f});
    const auto botCenter = static_cast<std::uint32_t>(mesh.vertices.size());
    mesh.vertices.push_back(Vec3{0.0f, -halfH, 0.0f});

    for (std::uint32_t y = 0; y + 1 < hSeg; ++y) {
        for (std::uint32_t s = 0; s < radSeg; ++s) {
            const std::uint32_t sn = (s + 1) % radSeg;
            const std::uint32_t a = y * radSeg + s;
            const std::uint32_t b = y * radSeg + sn;
            const std::uint32_t c = (y + 1) * radSeg + sn;
            const std::uint32_t d = (y + 1) * radSeg + s;
            mesh.indices.push_back(a); mesh.indices.push_back(c); mesh.indices.push_back(b);
            mesh.indices.push_back(a); mesh.indices.push_back(d); mesh.indices.push_back(c);
        }
    }
    const std::uint32_t topRing = (hSeg - 1) * radSeg;
    for (std::uint32_t s = 0; s < radSeg; ++s) {
        const std::uint32_t sn = (s + 1) % radSeg;
        mesh.indices.push_back(topRing + s); mesh.indices.push_back(apexIdx); mesh.indices.push_back(topRing + sn);
        mesh.indices.push_back(botCenter); mesh.indices.push_back(s); mesh.indices.push_back(sn);
    }

    rebuildDerivedData(mesh);
    return mesh;
}

Mesh makeCapsule(float radius, float cylinderHeight, std::uint32_t radialSegments, std::uint32_t ringSegments) {
    const float r = std::max(0.05f, radius);
    const float halfH = std::max(0.0f, cylinderHeight * 0.5f);
    const std::uint32_t radSeg = std::clamp(radialSegments, 8u, 128u);
    const std::uint32_t hemiSeg = std::clamp(ringSegments, 3u, 32u);

    Mesh mesh;
    const auto botPole = static_cast<std::uint32_t>(mesh.vertices.size());
    mesh.vertices.push_back(Vec3{0.0f, -halfH - r, 0.0f});

    // Bottom hemisphere rings
    for (std::uint32_t i = 1; i <= hemiSeg; ++i) {
        const float phi = -kPi * 0.5f + (static_cast<float>(i) / static_cast<float>(hemiSeg)) * (kPi * 0.5f);
        const float py = -halfH + r * std::sin(phi);
        const float pr = r * std::cos(phi);
        for (std::uint32_t s = 0; s < radSeg; ++s) {
            const float ang = (static_cast<float>(s) / static_cast<float>(radSeg)) * kTwoPi;
            mesh.vertices.push_back(Vec3{pr * std::cos(ang), py, pr * std::sin(ang)});
        }
    }
    // Top hemisphere rings
    for (std::uint32_t i = 0; i < hemiSeg; ++i) {
        const float phi = (static_cast<float>(i) / static_cast<float>(hemiSeg)) * (kPi * 0.5f);
        const float py = halfH + r * std::sin(phi);
        const float pr = r * std::cos(phi);
        for (std::uint32_t s = 0; s < radSeg; ++s) {
            const float ang = (static_cast<float>(s) / static_cast<float>(radSeg)) * kTwoPi;
            mesh.vertices.push_back(Vec3{pr * std::cos(ang), py, pr * std::sin(ang)});
        }
    }
    const auto topPole = static_cast<std::uint32_t>(mesh.vertices.size());
    mesh.vertices.push_back(Vec3{0.0f, halfH + r, 0.0f});

    const std::uint32_t totalRings = hemiSeg * 2;
    // Bottom cap fan
    for (std::uint32_t s = 0; s < radSeg; ++s) {
        const std::uint32_t sn = (s + 1) % radSeg;
        mesh.indices.push_back(botPole);
        mesh.indices.push_back(1 + s);
        mesh.indices.push_back(1 + sn);
    }
    // Ring quads
    for (std::uint32_t ring = 0; ring + 1 < totalRings; ++ring) {
        const std::uint32_t r0 = 1 + ring * radSeg;
        const std::uint32_t r1 = 1 + (ring + 1) * radSeg;
        for (std::uint32_t s = 0; s < radSeg; ++s) {
            const std::uint32_t sn = (s + 1) % radSeg;
            mesh.indices.push_back(r0 + s); mesh.indices.push_back(r1 + sn); mesh.indices.push_back(r0 + sn);
            mesh.indices.push_back(r0 + s); mesh.indices.push_back(r1 + s); mesh.indices.push_back(r1 + sn);
        }
    }
    // Top cap fan
    const std::uint32_t lastRing = 1 + (totalRings - 1) * radSeg;
    for (std::uint32_t s = 0; s < radSeg; ++s) {
        const std::uint32_t sn = (s + 1) % radSeg;
        mesh.indices.push_back(topPole);
        mesh.indices.push_back(lastRing + sn);
        mesh.indices.push_back(lastRing + s);
    }

    rebuildDerivedData(mesh);
    return mesh;
}

Mesh makeCurveTube(std::span<const Vec3> controlPoints,
                   float startRadius,
                   float endRadius,
                   std::uint32_t radialSegments,
                   std::uint32_t stepsPerSegment) {
    if (controlPoints.size() < 2) {
        return makeCylinder(startRadius, 1.5f, radialSegments, 8);
    }

    const std::uint32_t radSeg = std::clamp(radialSegments, 6u, 64u);
    const std::uint32_t steps = std::clamp(stepsPerSegment, 2u, 32u);
    const float rStart = std::max(0.01f, startRadius);
    const float rEnd = std::max(0.005f, endRadius);

    // Sample Catmull-Rom spline points.
    std::vector<Vec3> spine;
    const std::size_t nCtrl = controlPoints.size();
    spine.reserve((nCtrl - 1) * steps + 1);
    for (std::size_t seg = 0; seg + 1 < nCtrl; ++seg) {
        const Vec3& p0 = controlPoints[seg == 0 ? 0 : seg - 1];
        const Vec3& p1 = controlPoints[seg];
        const Vec3& p2 = controlPoints[seg + 1];
        const Vec3& p3 = controlPoints[seg + 2 < nCtrl ? seg + 2 : nCtrl - 1];
        for (std::uint32_t s = 0; s < steps; ++s) {
            const float t = static_cast<float>(s) / static_cast<float>(steps);
            spine.push_back(catmullRom(p0, p1, p2, p3, t));
        }
    }
    spine.push_back(controlPoints.back());

    Mesh mesh;
    Vec3 prevTangent = normalizedOrZero(spine[1] - spine[0]);
    if (lengthSq(prevTangent) < 0.5f) {
        prevTangent = {0.0f, 1.0f, 0.0f};
    }
    Vec3 normal{};
    Vec3 binormal{};
    buildOrthonormalBasis(prevTangent, normal, binormal);

    const std::size_t ringCount = spine.size();
    mesh.vertices.reserve(ringCount * radSeg + 2);

    for (std::size_t i = 0; i < ringCount; ++i) {
        Vec3 tangent{};
        if (i == 0) tangent = normalizedOrZero(spine[1] - spine[0]);
        else if (i + 1 == ringCount) tangent = normalizedOrZero(spine[i] - spine[i - 1]);
        else tangent = normalizedOrZero(spine[i + 1] - spine[i - 1]);
        if (lengthSq(tangent) < 0.5f) tangent = prevTangent;

        // Parallel-transport frame to eliminate Frenet twist flips.
        const Vec3 rotAxis = cross(prevTangent, tangent);
        const float sinA = length(rotAxis);
        if (sinA > 1e-5f) {
            const Vec3 k = rotAxis / sinA;
            const float cosA = std::clamp(dot(prevTangent, tangent), -1.0f, 1.0f);
            auto rodrigues = [&](const Vec3& v) {
                return v * cosA + cross(k, v) * sinA + k * dot(k, v) * (1.0f - cosA);
            };
            normal = normalizedOrZero(rodrigues(normal));
            binormal = normalizedOrZero(cross(tangent, normal));
        }
        prevTangent = tangent;

        const float u = static_cast<float>(i) / static_cast<float>(std::max<std::size_t>(1, ringCount - 1));
        const float radius = rStart + (rEnd - rStart) * u;

        for (std::uint32_t s = 0; s < radSeg; ++s) {
            const float ang = (static_cast<float>(s) / static_cast<float>(radSeg)) * kTwoPi;
            const Vec3 offset = (normal * std::cos(ang) + binormal * std::sin(ang)) * radius;
            mesh.vertices.push_back(spine[i] + offset);
        }
    }

    for (std::size_t i = 0; i + 1 < ringCount; ++i) {
        const auto r0 = static_cast<std::uint32_t>(i * radSeg);
        const auto r1 = static_cast<std::uint32_t>((i + 1) * radSeg);
        for (std::uint32_t s = 0; s < radSeg; ++s) {
            const std::uint32_t sn = (s + 1) % radSeg;
            mesh.indices.push_back(r0 + s); mesh.indices.push_back(r0 + sn); mesh.indices.push_back(r1 + sn);
            mesh.indices.push_back(r0 + s); mesh.indices.push_back(r1 + sn); mesh.indices.push_back(r1 + s);
        }
    }

    // Start & end caps
    const auto startCenter = static_cast<std::uint32_t>(mesh.vertices.size());
    mesh.vertices.push_back(spine.front());
    const auto endCenter = static_cast<std::uint32_t>(mesh.vertices.size());
    mesh.vertices.push_back(spine.back());
    const auto lastRing = static_cast<std::uint32_t>((ringCount - 1) * radSeg);
    for (std::uint32_t s = 0; s < radSeg; ++s) {
        const std::uint32_t sn = (s + 1) % radSeg;
        mesh.indices.push_back(startCenter); mesh.indices.push_back(sn); mesh.indices.push_back(s);
        mesh.indices.push_back(endCenter); mesh.indices.push_back(lastRing + s); mesh.indices.push_back(lastRing + sn);
    }

    rebuildDerivedData(mesh);
    return mesh;
}

void insertMeshStamp(Mesh& target,
                     const Mesh& stamp,
                     const Vec3& position,
                     const Vec3& normal,
                     float scale,
                     bool mirrorX) {
    appendOrientedStamp(target, stamp, position, normal, scale);
    if (mirrorX && std::abs(position.x) > 1e-4f) {
        const Vec3 mirrorPos{-position.x, position.y, position.z};
        const Vec3 mirrorNorm{-normal.x, normal.y, normal.z};
        appendOrientedStamp(target, stamp, mirrorPos, mirrorNorm, scale);
    }
    rebuildDerivedData(target);
}

Mesh makeStampPattern(std::span<const Vec3> controlPoints,
                      const Mesh& stamp,
                      std::uint32_t count,
                      float scale) {
    Mesh pattern;
    if (controlPoints.size() < 2 || stamp.empty() || count == 0 ||
        count > 512 || !std::isfinite(scale) || scale <= 1e-5f) {
        return pattern;
    }

    std::vector<float> lengths(controlPoints.size(), 0.0f);
    for (std::size_t i = 1; i < controlPoints.size(); ++i) {
        const float segmentLength = length(controlPoints[i] - controlPoints[i - 1]);
        if (!std::isfinite(segmentLength)) return {};
        lengths[i] = lengths[i - 1] + segmentLength;
    }
    const float totalLength = lengths.back();
    if (totalLength <= 1e-5f) return {};

    for (std::uint32_t instance = 0; instance < count; ++instance) {
        const float distanceAlong = count == 1
            ? totalLength * 0.5f
            : totalLength * static_cast<float>(instance) / static_cast<float>(count - 1);
        const auto upper = std::upper_bound(lengths.begin(), lengths.end(), distanceAlong);
        const std::size_t segment = std::clamp<std::size_t>(
            static_cast<std::size_t>(std::distance(lengths.begin(), upper)) - 1,
            0, controlPoints.size() - 2);
        const float segmentLength = lengths[segment + 1] - lengths[segment];
        const float t = segmentLength > 1e-5f
            ? (distanceAlong - lengths[segment]) / segmentLength
            : 0.0f;
        const Vec3 position = controlPoints[segment] +
            (controlPoints[segment + 1] - controlPoints[segment]) * t;
        const Vec3 tangent = normalizedOrZero(controlPoints[segment + 1] - controlPoints[segment]);
        appendOrientedStamp(pattern, stamp, position, tangent, scale);
    }

    if (!pattern.empty()) rebuildDerivedData(pattern);
    return pattern;
}

}  // namespace sculptforge
