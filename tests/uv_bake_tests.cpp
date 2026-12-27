#include "core/Document.hpp"
#include "core/Mesh.hpp"
#include "core/UVStudio.hpp"
#include "core/UvUnwrap.hpp"
#include "io/ObjIO.hpp"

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

void testUvUnwrapBakeAndObjRoundTrip() {
    Document doc(makeSubdividedSphere(1.0f, 6), "UvTest");
    for (Vec3& c : doc.mesh().colors) {
        c = Vec3{0.9f, 0.25f, 0.15f};
    }

    EXPECT(doc.unwrapActiveSubToolUvs(true));
    const Mesh& unwrapped = doc.mesh();
    EXPECT(unwrapped.uvs.size() == unwrapped.vertexCount());
    for (const Vec2& uv : unwrapped.uvs) {
        EXPECT(std::isfinite(uv.u) && std::isfinite(uv.v));
        EXPECT(uv.u >= 0.0f && uv.u <= 1.0f);
        EXPECT(uv.v >= 0.0f && uv.v <= 1.0f);
    }

    // Bake polypaint into 128x128 RGBA8 texture.
    const TextureImage tex = bakeVertexColorToTexture(unwrapped, 128, 128);
    EXPECT(!tex.empty());
    EXPECT(tex.width == 128u && tex.height == 128u);

    int redPixels = 0;
    for (std::size_t i = 0; i < 128u * 128u; ++i) {
        if (tex.rgba[i * 4 + 0] > 200u && tex.rgba[i * 4 + 1] < 90u) {
            ++redPixels;
        }
    }
    EXPECT(redPixels > 5000);

    // OBJ export/import preserves UVs.
    std::ostringstream oss;
    EXPECT(writeObj(oss, unwrapped).ok);
    std::istringstream iss(oss.str());
    auto reloaded = readObj(iss);
    EXPECT(reloaded.ok());
    if (reloaded.ok()) {
        EXPECT(reloaded.value->uvs.size() == unwrapped.vertexCount());
    }
}

}  // namespace

int main() {
    testUvUnwrapBakeAndObjRoundTrip();

    // Two perpendicular faces sharing edge 0-1, with different starting corners.
    for (bool sharedStart : {true, false}) {
        Mesh mesh;
        mesh.vertices = {{0,0,0}, {1,0,0}, {0,1,0}, {0,0,1}};
        mesh.indices = {0,1,2, 0,3,1};
        if (!sharedStart) mesh.indices = {2,0,1, 3,1,0};
        mesh.masks = {0.25f, 0.5f, 0.75f, 1.0f};
        EXPECT(cutUvSeamsByAngle(mesh, 100.f) == 0);
        EXPECT(cutUvSeamsByAngle(mesh, 60.f) == 1);
        EXPECT(mesh.vertexCount() == 6);
        EXPECT(mesh.masks[mesh.indices[sharedStart ? 3 : 5]] == 0.25f);
        EXPECT(cutUvSeamsByAngle(mesh, 60.f) == 0);
    }
    Mesh incomplete;
    incomplete.vertices = {{0,0,0}, {1,0,0}, {0,1,0}};
    incomplete.indices = {0,1,2, 0,3,1};
    EXPECT(cutUvSeamsByAngle(incomplete, 60.f) == 0);
    EXPECT(incomplete.normals.empty());

    if (g_failures > 0) {
        std::cerr << g_failures << " uv/bake test failure(s)\n";
        return 1;
    }
    std::cout << "All uv & bake tests passed.\n";
    return 0;
}
