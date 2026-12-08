#include "core/Document.hpp"
#include "core/Mesh.hpp"
#include "io/ObjIO.hpp"
#include "io/SforgeProjectIO.hpp"
#include "io/StlIO.hpp"

#include <cmath>
#include <iostream>
#include <sstream>
#include <string>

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

void testObjRoundTripAndErrors() {
    const Mesh sphere = makeSubdividedSphere(1.25f, 6);
    std::ostringstream oss;
    EXPECT(writeObj(oss, sphere).ok);

    std::istringstream iss(oss.str());
    auto loaded = readObj(iss);
    EXPECT(loaded.ok());
    if (loaded.ok()) {
        EXPECT(loaded.value->vertexCount() == sphere.vertexCount());
        EXPECT(loaded.value->triangleCount() == sphere.triangleCount());
    }

    // Negative relative indices + quad triangulation
    std::istringstream quadObj(
        "v 0 0 0\n"
        "v 1 0 0\n"
        "v 1 1 0\n"
        "v 0 1 0\n"
        "f -4 -3 -2 -1\n");
    auto quad = readObj(quadObj);
    EXPECT(quad.ok());
    if (quad.ok()) {
        EXPECT(quad.value->triangleCount() == 2u);
    }

    // Error cases
    std::istringstream empty("");
    EXPECT(!readObj(empty).ok());

    std::istringstream nanObj("v nan 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n");
    EXPECT(!readObj(nanObj).ok());

    std::istringstream oobObj("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 99\n");
    EXPECT(!readObj(oobObj).ok());
}

void testStlRoundTripAndErrors() {
    const Mesh sphere = makeSubdividedSphere(1.0f, 6);
    std::ostringstream binOut(std::ios::binary);
    EXPECT(writeBinaryStl(binOut, sphere).ok);

    std::istringstream binIn(binOut.str(), std::ios::binary);
    auto loadedBin = readStl(binIn);
    EXPECT(loadedBin.ok());
    if (loadedBin.ok()) {
        EXPECT(loadedBin.value->triangleCount() == sphere.triangleCount());
        // Quantized spatial-hash welding should reconstruct the exact shared vertex count.
        EXPECT(loadedBin.value->vertexCount() == sphere.vertexCount());
    }

    // ASCII STL round-trip
    std::istringstream asciiStl(
        "solid tri\n"
        "  facet normal 0 0 1\n"
        "    outer loop\n"
        "      vertex 0 0 0\n"
        "      vertex 1 0 0\n"
        "      vertex 0 1 0\n"
        "    endloop\n"
        "  endfacet\n"
        "endsolid tri\n");
    auto loadedAscii = readStl(asciiStl);
    EXPECT(loadedAscii.ok());
    if (loadedAscii.ok()) {
        EXPECT(loadedAscii.value->vertexCount() == 3u);
        EXPECT(loadedAscii.value->triangleCount() == 1u);
    }

    // Error cases
    std::istringstream empty("");
    EXPECT(!readStl(empty).ok());

    std::istringstream badAscii("solid broken\nvertex nan 0 0\nendsolid broken\n");
    EXPECT(!readStl(badAscii).ok());

    std::istringstream truncBin(binOut.str().substr(0, 100), std::ios::binary);
    EXPECT(!readStl(truncBin).ok());
}

void testSforgeRoundTripAndValidation() {
    Document doc(makeSubdividedSphere(1.5f, 6), "HeroBust");
    std::ostringstream out(std::ios::binary);
    EXPECT(writeSforgeStream(out, doc).ok);
    const std::string bytes = out.str();

    std::istringstream in(bytes, std::ios::binary);
    auto loaded = readSforgeStream(in);
    EXPECT(loaded.ok());
    if (loaded.ok()) {
        EXPECT(loaded.value->name() == "HeroBust");
        EXPECT(!loaded.value->isDirty());
        EXPECT(loaded.value->mesh().vertexCount() == doc.mesh().vertexCount());
        EXPECT(loaded.value->mesh().triangleCount() == doc.mesh().triangleCount());
    }

    // Truncated file rejected
    std::istringstream trunc(bytes.substr(0, bytes.size() / 2), std::ios::binary);
    EXPECT(!readSforgeStream(trunc).ok());

    // Future schema version rejected
    std::string futureVer = bytes;
    futureVer[4] = 99;
    std::istringstream futIn(futureVer, std::ios::binary);
    EXPECT(!readSforgeStream(futIn).ok());

    // Corrupted payload byte rejected by CRC32
    std::string corrupted = bytes;
    corrupted[corrupted.size() - 5] ^= 0x55;
    std::istringstream corrIn(corrupted, std::ios::binary);
    EXPECT(!readSforgeStream(corrIn).ok());
}

}  // namespace

int main() {
    testObjRoundTripAndErrors();
    testStlRoundTripAndErrors();
    testSforgeRoundTripAndValidation();
    if (g_failures > 0) {
        std::cerr << g_failures << " IO test failure(s)\n";
        return 1;
    }
    std::cout << "All IO tests passed.\n";
    return 0;
}
