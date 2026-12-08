#include "core/Primitives.hpp"

#include <array>
#include <cmath>
#include <iostream>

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

void testPrimitivesValid() {
    for (const Mesh& m : {makeBox(), makeCylinder(), makeTorus(), makeCone(), makeCapsule()}) {
        EXPECT(!m.empty());
        EXPECT(m.bounds.valid);
        for (const Vec3& v : m.vertices) {
            EXPECT(isFinite(v));
        }
        for (const std::uint32_t idx : m.indices) {
            EXPECT(idx < m.vertexCount());
        }
    }
}

void testCurveTubeAndImmStamp() {
    const std::array<Vec3, 4> pts{
        Vec3{-1.0f, 0.0f, 0.0f},
        Vec3{-0.3f, 0.6f, 0.2f},
        Vec3{0.4f, 0.8f, -0.2f},
        Vec3{1.1f, 0.1f, 0.0f},
    };
    const Mesh tube = makeCurveTube(pts, 0.2f, 0.05f, 12, 6);
    EXPECT(!tube.empty());
    EXPECT(tube.triangleCount() > 100u);
    for (const Vec3& v : tube.vertices) {
        EXPECT(isFinite(v));
    }

    Mesh target = makeSubdividedSphere(1.0f, 6);
    const std::size_t beforeVerts = target.vertexCount();
    const Mesh stamp = makeCone(0.5f, 1.0f, 12, 2);
    insertMeshStamp(target, stamp, Vec3{0.5f, 0.0f, 0.86f}, Vec3{0.5f, 0.0f, 0.86f}, 0.25f, true);
    // Mirror-X inserts 2 copies of the stamp.
    EXPECT(target.vertexCount() == beforeVerts + stamp.vertexCount() * 2u);
}

}  // namespace

int main() {
    testPrimitivesValid();
    testCurveTubeAndImmStamp();
    if (g_failures > 0) {
        std::cerr << g_failures << " primitives/curve test failure(s)\n";
        return 1;
    }
    std::cout << "All primitives & curve tests passed.\n";
    return 0;
}
