#pragma once

#include "core/Mesh.hpp"

#include <cstdint>
#include <vector>

namespace sculptforge {

std::vector<std::vector<std::uint32_t>> buildVertexAdjacency(const Mesh& mesh);

}  // namespace sculptforge
