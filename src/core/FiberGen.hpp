#pragma once

#include "core/Mesh.hpp"

#include <cstdint>

namespace sculptforge {

struct FiberSettings {
    std::uint32_t maxStrands = 400;
    float length = 0.45f;
    float rootRadius = 0.022f;
    float tipRadius = 0.003f;
    float gravity = 0.35f;
    float jitter = 0.18f;
    std::uint32_t segments = 5;
    std::uint32_t seed = 42;
};

// Generates tapered 3-sided tubular hair/fiber strands from unmasked emitter triangles.
Mesh generateFibers(const Mesh& emitter, const FiberSettings& settings);

}  // namespace sculptforge
