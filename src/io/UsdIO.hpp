#pragma once

#include "core/Document.hpp"
#include "io/IoResult.hpp"

#include <istream>
#include <ostream>

namespace sculptforge {

// License-clean OpenUSD ASCII (.usda) multi-subtool exporter and importer.
IoStatus writeUsda(std::ostream& out, const Document& document);
IoResult<Document> readUsda(std::istream& in);

}  // namespace sculptforge
