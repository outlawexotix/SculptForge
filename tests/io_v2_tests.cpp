#include "core/Brush.hpp"
#include "core/Document.hpp"
#include "core/Mesh.hpp"
#include "io/ObjIO.hpp"
#include "io/PlyIO.hpp"
#include "io/SforgeProjectIO.hpp"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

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

std::uint32_t testCrc32(const std::uint8_t* data, std::size_t len) noexcept {
    std::uint32_t crc = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b) {
            const std::uint32_t mask = static_cast<std::uint32_t>(-static_cast<std::int32_t>(crc & 1u));
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

void pushU32(std::vector<std::uint8_t>& b, std::uint32_t v) {
    b.push_back(static_cast<std::uint8_t>(v & 0xFFu));
    b.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFFu));
    b.push_back(static_cast<std::uint8_t>((v >> 16) & 0xFFu));
    b.push_back(static_cast<std::uint8_t>((v >> 24) & 0xFFu));
}

void pushF32(std::vector<std::uint8_t>& b, float f) {
    std::uint32_t bits = 0;
    std::memcpy(&bits, &f, sizeof(float));
    pushU32(b, bits);
}

void testPlyAsciiAndBinaryWithColors() {
    Mesh sphere = makeSubdividedSphere(1.0f, 5);
    sphere.colors[0] = Vec3{1.0f, 0.0f, 0.5f};

    std::ostringstream binOut(std::ios::binary);
    EXPECT(writeBinaryPly(binOut, sphere).ok);

    std::istringstream binIn(binOut.str(), std::ios::binary);
    auto loadedBin = readPly(binIn);
    EXPECT(loadedBin.ok());
    if (loadedBin.ok()) {
        EXPECT(loadedBin.value->vertexCount() == sphere.vertexCount());
        EXPECT(loadedBin.value->triangleCount() == sphere.triangleCount());
        EXPECT(std::abs(loadedBin.value->colors[0].x - 1.0f) < 0.01f);
        EXPECT(std::abs(loadedBin.value->colors[0].z - 0.5f) < 0.01f);
    }

    // ASCII PLY with uchar RGB
    std::istringstream asciiPly(
        "ply\n"
        "format ascii 1.0\n"
        "element vertex 3\n"
        "property float x\n"
        "property float y\n"
        "property float z\n"
        "property uchar red\n"
        "property uchar green\n"
        "property uchar blue\n"
        "element face 1\n"
        "property list uchar int vertex_indices\n"
        "end_header\n"
        "0 0 0 255 0 0\n"
        "1 0 0 0 255 0\n"
        "0 1 0 0 0 255\n"
        "3 0 1 2\n");
    auto loadedAscii = readPly(asciiPly);
    EXPECT(loadedAscii.ok());
    if (loadedAscii.ok()) {
        EXPECT(loadedAscii.value->vertexCount() == 3u);
        EXPECT(loadedAscii.value->triangleCount() == 1u);
        EXPECT(loadedAscii.value->colors[0].x > 0.99f);
        EXPECT(loadedAscii.value->colors[1].y > 0.99f);
        EXPECT(loadedAscii.value->colors[2].z > 0.99f);
    }

    // Negative PLY checks
    std::istringstream empty("");
    EXPECT(!readPly(empty).ok());
    std::istringstream trunc(binOut.str().substr(0, 60), std::ios::binary);
    EXPECT(!readPly(trunc).ok());
}

void testObjVertexColorRoundTrip() {
    Mesh sphere = makeSubdividedSphere(1.0f, 4);
    sphere.colors[0] = Vec3{0.2f, 0.9f, 0.3f};

    std::ostringstream oss;
    EXPECT(writeObj(oss, sphere).ok);

    std::istringstream iss(oss.str());
    auto loaded = readObj(iss);
    EXPECT(loaded.ok());
    if (loaded.ok()) {
        EXPECT(std::abs(loaded.value->colors[0].y - 0.9f) < 1e-3f);
    }
}

void testSforgeV1MigrationToV2() {
    // Construct a genuine Phase 1 schema version 1 binary stream.
    const Mesh sphere = makeSubdividedSphere(1.0f, 4);
    std::vector<std::uint8_t> body;

    const std::string name = "LegacyV1";
    body.insert(body.end(), {'N', 'A', 'M', 'E'});
    pushU32(body, static_cast<std::uint32_t>(name.size()));
    body.insert(body.end(), name.begin(), name.end());

    std::vector<std::uint8_t> meshPayload;
    pushU32(meshPayload, static_cast<std::uint32_t>(sphere.vertices.size()));
    pushU32(meshPayload, static_cast<std::uint32_t>(sphere.indices.size()));
    for (const Vec3& v : sphere.vertices) {
        pushF32(meshPayload, v.x);
        pushF32(meshPayload, v.y);
        pushF32(meshPayload, v.z);
    }
    for (const std::uint32_t idx : sphere.indices) {
        pushU32(meshPayload, idx);
    }
    body.insert(body.end(), {'M', 'E', 'S', 'H'});
    pushU32(body, static_cast<std::uint32_t>(meshPayload.size()));
    body.insert(body.end(), meshPayload.begin(), meshPayload.end());

    std::vector<std::uint8_t> fileBytes{'S', 'F', 'G', 'E'};
    pushU32(fileBytes, 1u);  // v1
    pushU32(fileBytes, 2u);  // 2 chunks
    pushU32(fileBytes, testCrc32(body.data(), body.size()));
    fileBytes.insert(fileBytes.end(), body.begin(), body.end());

    std::istringstream in(
        std::string(reinterpret_cast<const char*>(fileBytes.data()), fileBytes.size()),
        std::ios::binary);
    auto migrated = readSforgeStream(in);
    EXPECT(migrated.ok());
    if (migrated.ok()) {
        EXPECT(migrated.value->name() == "LegacyV1");
        EXPECT(migrated.value->subTools().size() == 1u);
        EXPECT(migrated.value->mesh().vertexCount() == sphere.vertexCount());
        EXPECT(migrated.value->mesh().triangleCount() == sphere.triangleCount());
    }
}

void testSforgeV2FullRoundTrip() {
    Document doc(makeSubdividedSphere(1.0f, 5), "Phase2Scene");
    doc.mesh().masks[0] = 0.75f;
    doc.mesh().colors[0] = Vec3{0.9f, 0.2f, 0.1f};
    EXPECT(doc.addLayer("Detail", false) != 0);
    doc.activeSubTool().layers[0].positionOffsets[1] = Vec3{0.0f, 0.25f, 0.0f};
    doc.activeSubTool().layers[0].intensity = 0.8f;
    doc.activeSubTool().evaluateLayers();

    doc.addSubTool(makeSubdividedSphere(0.6f, 4), "Crown", false);
    Transform t;
    t.position = {0.0f, 1.5f, 0.0f};
    t.rotationDegrees = {0.0f, 45.0f, 0.0f};
    doc.setActiveSubToolTransform(t, false);

    std::ostringstream out(std::ios::binary);
    EXPECT(writeSforgeStream(out, doc).ok);

    std::istringstream in(out.str(), std::ios::binary);
    auto loaded = readSforgeStream(in);
    EXPECT(loaded.ok());
    if (loaded.ok()) {
        EXPECT(loaded.value->name() == "Phase2Scene");
        EXPECT(loaded.value->subTools().size() == 2u);
        EXPECT(loaded.value->activeSubToolIndex() == 1u);
        EXPECT(loaded.value->subTools()[0].layers.size() == 1u);
        EXPECT(std::abs(loaded.value->subTools()[0].layers[0].intensity - 0.8f) < 1e-4f);
        EXPECT(std::abs(loaded.value->subTools()[0].mesh.masks[0] - 0.75f) < 1e-4f);
        EXPECT(std::abs(loaded.value->subTools()[0].mesh.colors[0].x - 0.9f) < 1e-4f);
        EXPECT(loaded.value->subTools()[1].name == "Crown");
        EXPECT(loaded.value->subTools()[1].transform == t);
    }

    // Future schema version (> 2) must be rejected cleanly.
    std::string fut = out.str();
    fut[4] = 3;
    std::istringstream futIn(fut, std::ios::binary);
    EXPECT(!readSforgeStream(futIn).ok());
}

}  // namespace

int main() {
    testPlyAsciiAndBinaryWithColors();
    testObjVertexColorRoundTrip();
    testSforgeV1MigrationToV2();
    testSforgeV2FullRoundTrip();
    if (g_failures > 0) {
        std::cerr << g_failures << " io_v2 test failure(s)\n";
        return 1;
    }
    std::cout << "All io_v2 tests passed.\n";
    return 0;
}
