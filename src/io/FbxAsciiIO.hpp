#pragma once

#include "core/Document.hpp"
#include "io/IoResult.hpp"

#include <istream>
#include <ostream>

namespace sculptforge {

// Dependency-free, license-clean FBX 7.4 ASCII (.fbx) exporter and importer.
IoStatus writeFbxAscii(std::ostream& out, const Document& document);
IoResult<Document> readFbxAscii(std::istream& in);

}  // namespace sculptforge
