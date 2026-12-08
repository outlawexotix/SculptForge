#pragma once

#include "core/Mesh.hpp"
#include "io/IoResult.hpp"

#include <istream>
#include <ostream>

namespace sculptforge {

// Reads ASCII or binary little-endian PLY (positions + optional RGB vertex colors).
IoResult<Mesh> readPly(std::istream& in);
IoStatus writeBinaryPly(std::ostream& out, const Mesh& mesh);

}  // namespace sculptforge
