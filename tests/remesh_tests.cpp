#include "core/Document.hpp"
#include "core/Mesh.hpp"
#include "core/Remesh.hpp"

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

void testVoxelRemeshAndAttributeTransfer() {
    Document doc(makeSubdividedSphere(1.0f, 8), "RemeshTest");
    for (Vec3& c : doc.mesh().colors) {
        c = Vec3{0.2f, 0.8f, 0.4f};
    }

    EXPECT(doc.remeshActiveSubTool(24, true));
    EXPECT(!doc.mesh().empty());
    EXPECT(doc.mesh().triangleCount() > 100u);
    EXPECT(doc.mesh().bounds.valid);
    const float halfX = (doc.mesh().bounds.max.x - doc.mesh().bounds.min.x) * 0.5f;
    const float halfY = (doc.mesh().bounds.max.y - doc.mesh().bounds.min.y) * 0.5f;
    const float halfZ = (doc.mesh().bounds.max.z - doc.mesh().bounds.min.z) * 0.5f;
    EXPECT(std::abs(halfX - 1.0f) < 0.15f);
    EXPECT(std::abs(halfY - 1.0f) < 0.15f);
    EXPECT(std::abs(halfZ - 1.0f) < 0.15f);

    // Transferred vertex colors should stay close to green.
    for (const Vec3& c : doc.mesh().colors) {
        EXPECT(isFinite(c));
        EXPECT(c.y > 0.6f);
    }

    // Undo restores original sphere.
    EXPECT(doc.history().undo(doc));
    EXPECT(doc.mesh().vertexCount() == 6u * 8u * 8u + 2u);
}

void testDecimationAndUndo() {
    Document doc(makeSubdividedSphere(1.0f, 10), "DecimateTest");
    const std::size_t origTris = doc.mesh().triangleCount();

    EXPECT(doc.decimateActiveSubTool(0.4f, true));
    EXPECT(!doc.mesh().empty());
    EXPECT(doc.mesh().triangleCount() < origTris);
    EXPECT(doc.mesh().triangleCount() <= static_cast<std::size_t>(origTris * 0.55));

    for (std::size_t i = 0; i < doc.mesh().indices.size(); ++i) {
        EXPECT(doc.mesh().indices[i] < doc.mesh().vertexCount());
    }

    EXPECT(doc.history().undo(doc));
    EXPECT(doc.mesh().triangleCount() == origTris);
}

}  // namespace

int main() {
    testVoxelRemeshAndAttributeTransfer();
    testDecimationAndUndo();
    if (g_failures > 0) {
        std::cerr << g_failures << " remesh test failure(s)\n";
        return 1;
    }
    std::cout << "All remesh tests passed.\n";
    return 0;
}
