#include "core/Document.hpp"
#include "core/Mesh.hpp"
#include "core/UvUnwrap.hpp"
#include "io/FbxAsciiIO.hpp"
#include "io/UsdIO.hpp"

#include <cmath>
#include <iostream>
#include <sstream>

namespace {

using namespace sculptforge;

int g_failures = 0;

void expect(bool cond, const char* expr, int line) {
    if (!cond) {
        std::cerr << "FAIL line " << line << ": " << expr << '\n';
        ++g_failures;
    }
}

#define EXPECT(cond) expect((cond), #cond, __LINE__)

void testUsdaRoundTripAndValidation() {
    Document doc(makeSubdividedSphere(1.0f, 4), "UsdHero");
    EXPECT(doc.unwrapActiveSubToolUvs(false));
    doc.mesh().colors[0] = Vec3{0.1f, 0.7f, 0.9f};

    doc.addSubTool(makeSubdividedSphere(0.5f, 4), "Crown", false);
    Transform t;
    t.position = {0.0f, 1.25f, 0.0f};
    doc.setActiveSubToolTransform(t, false);

    std::ostringstream out;
    EXPECT(writeUsda(out, doc).ok);

    std::istringstream in(out.str());
    auto loaded = readUsda(in);
    EXPECT(loaded.ok());
    if (loaded.ok()) {
        EXPECT(loaded.value->subTools().size() == 2u);
        EXPECT(loaded.value->subTools()[0].mesh.uvs.size() == doc.subTools()[0].mesh.vertexCount());
        EXPECT(std::abs(loaded.value->subTools()[0].mesh.colors[0].z - 0.9f) < 1e-3f);
        EXPECT(std::abs(loaded.value->subTools()[1].transform.position.y - 1.25f) < 1e-4f);
    }

    std::istringstream bad("not a usda file");
    EXPECT(!readUsda(bad).ok());
}

void testFbxAsciiRoundTripAndValidation() {
    Document doc(makeSubdividedSphere(1.0f, 4), "FbxHero");
    EXPECT(doc.unwrapActiveSubToolUvs(false));

    std::ostringstream out;
    EXPECT(writeFbxAscii(out, doc).ok);

    std::istringstream in(out.str());
    auto loaded = readFbxAscii(in);
    EXPECT(loaded.ok());
    if (loaded.ok()) {
        EXPECT(loaded.value->subTools().size() == 1u);
        EXPECT(loaded.value->mesh().vertexCount() == doc.mesh().vertexCount());
        EXPECT(loaded.value->mesh().triangleCount() == doc.mesh().triangleCount());
        EXPECT(loaded.value->mesh().uvs.size() == doc.mesh().vertexCount());
    }

    std::istringstream bad("Kaydara FBX Binary");
    EXPECT(!readFbxAscii(bad).ok());
}

}  // namespace

int main() {
    testUsdaRoundTripAndValidation();
    testFbxAsciiRoundTripAndValidation();
    if (g_failures > 0) {
        std::cerr << g_failures << " exchange_v3 test failure(s)\n";
        return 1;
    }
    std::cout << "All exchange_v3 tests passed.\n";
    return 0;
}
