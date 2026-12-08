#include "core/Document.hpp"
#include "core/PoseRig.hpp"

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

void testPoseRotateMaskRespectAndUndo() {
    Document doc(makeSubdividedSphere(1.0f, 6), "PoseTest");
    // Mask vertex 0 completely so it stays pinned during pose rotation.
    doc.mesh().masks[0] = 1.0f;
    const Vec3 pinnedOrig = doc.mesh().vertices[0];
    const Vec3 freeOrig = doc.mesh().vertices[1];

    EXPECT(poseRotateUnmasked(doc, Vec3{0.0f, 0.0f, 0.0f}, Vec3{0.0f, 1.0f, 0.0f}, 90.0f, true));
    EXPECT(doc.mesh().vertices[0] == pinnedOrig);
    EXPECT(length(doc.mesh().vertices[1] - freeOrig) > 0.05f);

    EXPECT(doc.history().undo(doc));
    EXPECT(length(doc.mesh().vertices[1] - freeOrig) < 1e-5f);
}

void testTimelineInterpolation() {
    Document doc;
    const std::uint64_t id = doc.activeSubTool().id;

    Timeline tl;
    tl.setDuration(4.0f);

    Transform t0;
    t0.position = {0.0f, 0.0f, 0.0f};
    Transform t1;
    t1.position = {0.0f, 2.0f, 0.0f};
    t1.rotationDegrees = {0.0f, 180.0f, 0.0f};

    tl.setKeyframe(0.0f, id, t0);
    tl.setKeyframe(2.0f, id, t1);

    const auto mid = tl.evaluate(id, 1.0f);
    EXPECT(mid.has_value());
    if (mid.has_value()) {
        EXPECT(std::abs(mid->position.y - 1.0f) < 1e-4f);
        EXPECT(std::abs(mid->rotationDegrees.y - 90.0f) < 1e-4f);
    }

    EXPECT(tl.applyAtTime(doc, 2.0f));
    EXPECT(std::abs(doc.activeSubTool().transform.position.y - 2.0f) < 1e-4f);
}

}  // namespace

int main() {
    testPoseRotateMaskRespectAndUndo();
    testTimelineInterpolation();
    if (g_failures > 0) {
        std::cerr << g_failures << " pose/timeline test failure(s)\n";
        return 1;
    }
    std::cout << "All pose & timeline tests passed.\n";
    return 0;
}
