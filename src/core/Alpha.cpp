#include "core/Alpha.hpp"

#include <algorithm>
#include <cmath>

namespace sculptforge {

namespace {

float hash2d(int x, int y) noexcept {
    std::uint32_t h = static_cast<std::uint32_t>(x) * 374761393u +
                      static_cast<std::uint32_t>(y) * 668265263u;
    h = (h ^ (h >> 13u)) * 1274126177u;
    h ^= (h >> 16u);
    return static_cast<float>(h & 0xFFFFu) / 65535.0f;
}

float valueNoise(float x, float y) noexcept {
    const int ix = static_cast<int>(std::floor(x));
    const int iy = static_cast<int>(std::floor(y));
    const float fx = x - static_cast<float>(ix);
    const float fy = y - static_cast<float>(iy);
    const float ux = fx * fx * (3.0f - 2.0f * fx);
    const float uy = fy * fy * (3.0f - 2.0f * fy);

    const float a = hash2d(ix, iy);
    const float b = hash2d(ix + 1, iy);
    const float c = hash2d(ix, iy + 1);
    const float d = hash2d(ix + 1, iy + 1);
    return (a * (1.0f - ux) + b * ux) * (1.0f - uy) + (c * (1.0f - ux) + d * ux) * uy;
}

}  // namespace

float AlphaMap::sample(float u, float v) const noexcept {
    if (!std::isfinite(u) || !std::isfinite(v)) {
        return 0.0f;
    }

    const float rSq = u * u + v * v;
    switch (kind) {
        case AlphaKind::SmoothRadial: {
            if (rSq >= 1.0f) {
                return 0.0f;
            }
            const float t = 1.0f - rSq;
            return t * t;
        }
        case AlphaKind::SharpRadial: {
            if (rSq >= 1.0f) {
                return 0.0f;
            }
            const float r = std::sqrt(rSq);
            const float t = 1.0f - r;
            return t * t;
        }
        case AlphaKind::Square: {
            const float au = std::abs(u);
            const float av = std::abs(v);
            if (au >= 1.0f || av >= 1.0f) {
                return 0.0f;
            }
            const float eu = 1.0f - au * au * au * au;
            const float ev = 1.0f - av * av * av * av;
            return std::clamp(eu * ev, 0.0f, 1.0f);
        }
        case AlphaKind::Noise: {
            if (rSq >= 1.0f) {
                return 0.0f;
            }
            const float env = (1.0f - rSq) * (1.0f - rSq);
            const float n = valueNoise(u * 4.5f + 17.0f, v * 4.5f + 31.0f);
            return std::clamp(env * (0.35f + 0.65f * n), 0.0f, 1.0f);
        }
        case AlphaKind::CustomImage: {
            if (width == 0 || height == 0 ||
                pixels.size() < static_cast<std::size_t>(width) * height) {
                if (rSq >= 1.0f) {
                    return 0.0f;
                }
                const float t = 1.0f - rSq;
                return t * t;
            }
            if (std::abs(u) > 1.0f || std::abs(v) > 1.0f) {
                return 0.0f;
            }
            const float tx = (u * 0.5f + 0.5f) * static_cast<float>(width - 1);
            const float ty = (v * 0.5f + 0.5f) * static_cast<float>(height - 1);
            const auto x0 = static_cast<std::uint32_t>(std::clamp(std::floor(tx), 0.0f, static_cast<float>(width - 1)));
            const auto y0 = static_cast<std::uint32_t>(std::clamp(std::floor(ty), 0.0f, static_cast<float>(height - 1)));
            const std::uint32_t x1 = std::min(width - 1, x0 + 1);
            const std::uint32_t y1 = std::min(height - 1, y0 + 1);
            const float fx = tx - static_cast<float>(x0);
            const float fy = ty - static_cast<float>(y0);

            const float p00 = pixels[static_cast<std::size_t>(y0) * width + x0];
            const float p10 = pixels[static_cast<std::size_t>(y0) * width + x1];
            const float p01 = pixels[static_cast<std::size_t>(y1) * width + x0];
            const float p11 = pixels[static_cast<std::size_t>(y1) * width + x1];
            const float top = p00 * (1.0f - fx) + p10 * fx;
            const float bot = p01 * (1.0f - fx) + p11 * fx;
            return std::clamp(top * (1.0f - fy) + bot * fy, 0.0f, 1.0f);
        }
    }
    return 0.0f;
}

}  // namespace sculptforge
