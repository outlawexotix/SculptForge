#pragma once

#include <cstdint>
#include <vector>

namespace sculptforge {

enum class AlphaKind {
    SmoothRadial,
    SharpRadial,
    Square,
    Noise,
    CustomImage,
};

struct AlphaMap {
    AlphaKind kind = AlphaKind::SmoothRadial;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::vector<float> pixels;  // Row-major grayscale in [0, 1]

    // Samples alpha on tangent-plane coordinates u, v in [-1, 1].
    [[nodiscard]] float sample(float u, float v) const noexcept;
};

}  // namespace sculptforge
