#include "core/Version.hpp"

#include <cstdlib>
#include <iostream>

namespace {

void require(bool cond, const char* msg) {
    if (!cond) {
        std::cerr << "FAIL: " << msg << '\n';
        std::exit(1);
    }
}

}  // namespace

int main() {
    using namespace sculptforge;

    const auto v010 = parseSemanticVersion("0.1.0");
    require(v010.has_value() && v010->major == 0 && v010->minor == 1 && v010->patch == 0,
            "parse 0.1.0");

    const auto vPrefix = parseSemanticVersion("v1.2.3-beta.1+exp");
    require(vPrefix.has_value() && vPrefix->major == 1 && vPrefix->minor == 2 && vPrefix->patch == 3,
            "parse v-prefixed prerelease");

    const auto vShort = parseSemanticVersion("2.4");
    require(vShort.has_value() && vShort->major == 2 && vShort->minor == 4 && vShort->patch == 0,
            "parse major.minor");

    require(!parseSemanticVersion("").has_value(), "reject empty");
    require(!parseSemanticVersion("abc").has_value(), "reject non-numeric");
    require(!parseSemanticVersion("1..2").has_value(), "reject double dot");

    require(isNewerVersion("0.1.0", "0.2.0"), "0.2.0 > 0.1.0");
    require(isNewerVersion("0.1.0", "v0.1.1"), "v0.1.1 > 0.1.0");
    require(isNewerVersion("0.9.9", "1.0.0"), "1.0.0 > 0.9.9");
    require(!isNewerVersion("0.1.0", "0.1.0"), "same version is not newer");
    require(!isNewerVersion("0.2.0", "0.1.9"), "older version is not newer");

    std::cout << "update_tests passed\n";
    return 0;
}
