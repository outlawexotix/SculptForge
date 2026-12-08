#pragma once

#include "core/Mesh.hpp"
#include "io/IoResult.hpp"

#include <istream>
#include <ostream>

namespace sculptforge {

// Reads ASCII or binary STL, rejecting NaN/Inf and welding vertices in O(N) via spatial hashing.
IoResult<Mesh> readStl(std::istream& in);
IoStatus writeBinaryStl(std::ostream& out, const Mesh& mesh);

}  // namespace sculptforge
