#include "core/Document.hpp"
#include "core/Mesh.hpp"
#include "core/Subdivision.hpp"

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

void testLoopSubdivisionTopologyAndSymmetry() {
    const Mesh coarse = makeSubdividedSphere(1.0f, 4);
    const SubdivisionResult sub = subdivideMesh(coarse);

    // Every triangle splits into 4 watertight triangles.
    EXPECT(sub.fineMesh.triangleCount() == coarse.triangleCount() * 4u);
    EXPECT(sub.fineMesh.vertexCount() == coarse.vertexCount() + sub.edgeParents.size());
    EXPECT(sub.fineMesh.colors.size() == sub.fineMesh.vertexCount());
    EXPECT(sub.fineMesh.masks.size() == sub.fineMesh.vertexCount());

    // Exact X-symmetry preserved after Loop subdivision.
    for (const Vec3& v : sub.fineMesh.vertices) {
        EXPECT(isFinite(v));
        const Vec3 mirror{-v.x, v.y, v.z};
        bool found = false;
        for (const Vec3& cand : sub.fineMesh.vertices) {
            if (length(cand - mirror) < 1e-4f) {
                found = true;
                break;
            }
        }
        EXPECT(found);
    }
}

void testMultiResDetailPropagation() {
    Document doc(makeSubdividedSphere(1.0f, 4), "SubdivTest");
    const std::size_t baseTris = doc.mesh().triangleCount();

    EXPECT(doc.subdivideActiveSubTool(true));
    EXPECT(doc.activeSubTool().subdivisionCount() == 2u);
    EXPECT(doc.activeSubTool().activeSubdivLevel == 1u);
    EXPECT(doc.mesh().triangleCount() == baseTris * 4u);

    // Step down to level 0, displace vertex 0 upward by +0.5, step back up to level 1.
    EXPECT(doc.setActiveSubdivisionLevel(0));
    EXPECT(doc.mesh().triangleCount() == baseTris);
    const float yBefore = doc.mesh().vertices[0].y;
    doc.mesh().vertices[0].y += 0.5f;

    EXPECT(doc.setActiveSubdivisionLevel(1));
    EXPECT(doc.mesh().triangleCount() == baseTris * 4u);
    // Vertex 0 at level 1 should reflect the +0.5 coarse displacement.
    EXPECT(std::abs(doc.mesh().vertices[0].y - (yBefore + 0.5f)) < 0.05f);

    // Undo subdivision returns cleanly to 1 level.
    EXPECT(doc.history().undo(doc));
    EXPECT(doc.activeSubTool().subdivisionCount() == 1u);
    EXPECT(doc.mesh().triangleCount() == baseTris);
}

}  // namespace

int main() {
    testLoopSubdivisionTopologyAndSymmetry();
    testMultiResDetailPropagation();
    if (g_failures > 0) {
        std::cerr << g_failures << " subdivision test failure(s)\n";
        return 1;
    }
    std::cout << "All subdivision tests passed.\n";
    return 0;
}
