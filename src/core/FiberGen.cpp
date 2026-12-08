#include "core/FiberGen.hpp"

#include <algorithm>
#include <cmath>
#include <random>

namespace sculptforge {

namespace {

constexpr float kTwoPi = 6.28318530717958647692f;

void makeFrame(const Vec3& dir, Vec3& outU, Vec3& outV) noexcept {
    const Vec3 up = (std::abs(dir.y) < 0.98f) ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{1.0f, 0.0f, 0.0f};
    outU = normalizedOrZero(cross(up, dir));
    outV = normalizedOrZero(cross(dir, outU));
}

}  // namespace

Mesh generateFibers(const Mesh& emitter, const FiberSettings& settings) {
    Mesh out;
    if (emitter.empty()) {
        return out;
    }

    const std::uint32_t maxStrands = std::clamp(settings.maxStrands, 1u, 5000u);
    const float strandLen = std::clamp(settings.length, 0.02f, 10.0f);
    const float rRoot = std::clamp(settings.rootRadius, 0.001f, 0.5f);
    const float rTip = std::clamp(settings.tipRadius, 0.0005f, rRoot);
    const float gravity = std::clamp(settings.gravity, -2.0f, 2.0f);
    const float jitter = std::clamp(settings.jitter, 0.0f, 1.0f);
    const std::uint32_t segs = std::clamp(settings.segments, 2u, 16u);

    const std::size_t triCount = emitter.triangleCount();
    const std::size_t vCount = emitter.vertices.size();

    // Collect candidate unmasked triangles.
    std::vector<std::uint32_t> candidates;
    candidates.reserve(triCount);
    for (std::size_t t = 0; t < triCount; ++t) {
        const std::uint32_t i0 = emitter.indices[t * 3 + 0];
        const std::uint32_t i1 = emitter.indices[t * 3 + 1];
        const std::uint32_t i2 = emitter.indices[t * 3 + 2];
        if (i0 >= vCount || i1 >= vCount || i2 >= vCount) {
            continue;
        }
        float maskAvg = 0.0f;
        if (i0 < emitter.masks.size() && i1 < emitter.masks.size() && i2 < emitter.masks.size()) {
            maskAvg = (emitter.masks[i0] + emitter.masks[i1] + emitter.masks[i2]) / 3.0f;
        }
        if (maskAvg < 0.75f) {
            candidates.push_back(static_cast<std::uint32_t>(t));
        }
    }
    if (candidates.empty()) {
        return out;
    }

    std::mt19937 rng(settings.seed);
    std::uniform_real_distribution<float> uni01(0.0f, 1.0f);
    std::uniform_real_distribution<float> uniSigned(-1.0f, 1.0f);
    std::uniform_int_distribution<std::size_t> triDist(0, candidates.size() - 1);

    constexpr std::uint32_t kSides = 3;
    const float stepLen = strandLen / static_cast<float>(segs);

    for (std::uint32_t strand = 0; strand < maxStrands; ++strand) {
        const std::uint32_t tri = candidates[triDist(rng)];
        const std::uint32_t i0 = emitter.indices[tri * 3 + 0];
        const std::uint32_t i1 = emitter.indices[tri * 3 + 1];
        const std::uint32_t i2 = emitter.indices[tri * 3 + 2];

        // Uniform random barycentric sample on triangle.
        float r1 = std::sqrt(uni01(rng));
        float r2 = uni01(rng);
        const float b0 = 1.0f - r1;
        const float b1 = r1 * (1.0f - r2);
        const float b2 = r1 * r2;

        Vec3 pos = emitter.vertices[i0] * b0 + emitter.vertices[i1] * b1 + emitter.vertices[i2] * b2;
        Vec3 dir = normalizedOrZero(cross(emitter.vertices[i1] - emitter.vertices[i0],
                                          emitter.vertices[i2] - emitter.vertices[i0]));
        if (lengthSq(dir) < 0.5f) {
            dir = {0.0f, 1.0f, 0.0f};
        }
        dir = normalizedOrZero(dir + Vec3{uniSigned(rng), uniSigned(rng), uniSigned(rng)} * jitter);

        Vec3 rootColor = Mesh::kDefaultClayColor;
        if (i0 < emitter.colors.size() && i1 < emitter.colors.size() && i2 < emitter.colors.size()) {
            rootColor = emitter.colors[i0] * b0 + emitter.colors[i1] * b1 + emitter.colors[i2] * b2;
        }

        const auto baseV = static_cast<std::uint32_t>(out.vertices.size());
        for (std::uint32_t k = 0; k <= segs; ++k) {
            const float t = static_cast<float>(k) / static_cast<float>(segs);
            const float rad = rRoot + (rTip - rRoot) * t;
            Vec3 uAxis{};
            Vec3 vAxis{};
            makeFrame(dir, uAxis, vAxis);

            for (std::uint32_t s = 0; s < kSides; ++s) {
                const float ang = (static_cast<float>(s) / static_cast<float>(kSides)) * kTwoPi;
                const Vec3 offset = (uAxis * std::cos(ang) + vAxis * std::sin(ang)) * rad;
                out.vertices.push_back(pos + offset);
                out.colors.push_back(rootColor);
                out.masks.push_back(0.0f);
            }

            if (k < segs) {
                dir = normalizedOrZero(dir + Vec3{0.0f, -gravity * 0.35f, 0.0f});
                pos += dir * stepLen;
            }
        }

        for (std::uint32_t k = 0; k < segs; ++k) {
            const std::uint32_t ring0 = baseV + k * kSides;
            const std::uint32_t ring1 = baseV + (k + 1) * kSides;
            for (std::uint32_t s = 0; s < kSides; ++s) {
                const std::uint32_t sn = (s + 1) % kSides;
                out.indices.push_back(ring0 + s); out.indices.push_back(ring0 + sn); out.indices.push_back(ring1 + sn);
                out.indices.push_back(ring0 + s); out.indices.push_back(ring1 + sn); out.indices.push_back(ring1 + s);
            }
        }
    }

    rebuildDerivedData(out);
    return out;
}

}  // namespace sculptforge
