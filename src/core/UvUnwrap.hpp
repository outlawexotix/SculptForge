#pragma once

#include "core/Mesh.hpp"

#include <cstdint>
#include <vector>

namespace sculptforge {

struct TextureImage {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::vector<std::uint8_t> rgba;  // Row-major RGBA8 (top-to-bottom)

    [[nodiscard]] bool empty() const noexcept {
        return width == 0 || height == 0 ||
               rgba.size() < static_cast<std::size_t>(width) * height * 4u;
    }
};

// Automatically unwraps a mesh into 6 non-overlapping triplanar atlas tiles in [0, 1] x [0, 1].
Mesh unwrapMeshBoxAtlas(const Mesh& input);

// Bakes per-vertex polypaint colors into an RGBA8 texture in UV space with edge dilation.
TextureImage bakeVertexColorToTexture(const Mesh& mesh,
                                      std::uint32_t width = 1024,
                                      std::uint32_t height = 1024,
                                      std::int32_t tileU = 0,
                                      std::int32_t tileV = 0);

}  // namespace sculptforge
