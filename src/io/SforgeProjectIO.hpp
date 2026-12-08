#pragma once

#include "core/Document.hpp"
#include "io/IoResult.hpp"

#include <istream>
#include <ostream>
#include <string>

namespace sculptforge {

// Pure C++ stream interface for chunk-framed .sforge v1 format (tested via CTest).
IoStatus writeSforgeStream(std::ostream& out, const Document& document);
IoResult<Document> readSforgeStream(std::istream& in);

}  // namespace sculptforge
