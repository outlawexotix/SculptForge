#pragma once

#include "core/Vec3.hpp"

#include <cstdint>
#include <string>
#include <unordered_map>

namespace sculptforge {

struct SculptLayer {
    std::uint64_t id = 1;
    std::string name = "Layer 1";
    bool visible = true;
    float intensity = 1.0f;  // [-1.0, 2.0]
    std::unordered_map<std::uint32_t, Vec3> positionOffsets;
};

}  // namespace sculptforge
