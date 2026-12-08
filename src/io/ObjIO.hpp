#pragma once

#include "core/Mesh.hpp"
#include "io/IoResult.hpp"

#include <istream>
#include <ostream>

namespace sculptforge {

IoResult<Mesh> readObj(std::istream& in);
IoStatus writeObj(std::ostream& out, const Mesh& mesh);

}  // namespace sculptforge
