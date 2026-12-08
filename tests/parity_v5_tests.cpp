#include "core/Brush.hpp"
#include "core/Document.hpp"
#include "core/Primitives.hpp"
#include "core/SelectionSets.hpp"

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

void testMorphTargetAndMorphBrush() {
    Document doc(makeSubdividedSphere(1.0f, 8), "MorphTest");
    const Vec3 origTop = doc.mesh().vertices[0];
    EXPECT(doc.storeMorphTarget());

    // Displace mesh away from morph target.
    doc.mesh().vertices[0] += Vec3{0.0f, 0.5f, 0.0f};
    const Vec3 movedTop = doc.mesh().vertices[0];

    // Switch swaps current and stored morph target, and is undoable.
    EXPECT(doc.switchMorphTarget(true));
    EXPECT(length(doc.mesh().vertices[0] - origTop) < 1e-5f);
    EXPECT(doc.history().undo(doc));
    EXPECT(length(doc.mesh().vertices[0] - movedTop) < 1e-5f);

    // Morph brush pulls vertices back toward stored morph target.
    EXPECT(doc.storeMorphTarget());
    doc.mesh().vertices[0] = origTop + Vec3{0.0f, 0.4f, 0.0f};
    recomputeNormals(doc.mesh());

    BrushSettings morph;
    morph.kind = BrushKind::Morph;
    morph.radius = 0.5f;
    morph.strength = 0.9f;
    morph.mirrorX = false;

    StrokeSession session;
    session.begin(doc, morph);
    EXPECT(session.step(StrokeSample{doc.mesh().vertices[0], Vec3{0.0f, 1.0f, 0.0f}, 1.0f, 0.01}));
    const auto deltas = session.end();
    EXPECT(!deltas.empty());
}

void testPolygroupsAndSelectionSets() {
    Document doc(makeBox(1.5f, 1.5f, 1.5f, 4), "PolygroupTest");
    const std::uint16_t groups = autoPolygroupsByNormalAngle(doc.mesh(), 35.0f);
    // A cube has 6 distinct planar faces -> 6 polygroups!
    EXPECT(groups == 6u);

    // Isolate group 0 to unmasked, save SelectionSet, clear mask, then restore SelectionSet.
    EXPECT(doc.isolatePolygroupToMask(0u, true));
    EXPECT(doc.saveSelectionSet("Face0"));
    EXPECT(doc.clearActiveMask(true));
    EXPECT(doc.mesh().masks[0] == 0.0f);

    EXPECT(doc.applySelectionSet(0, true));
    bool hasMasked = false;
    for (float m : doc.mesh().masks) {
        if (m > 0.5f) {
            hasMasked = true;
            break;
        }
    }
    EXPECT(hasMasked);
}

}  // namespace

int main() {
    testMorphTargetAndMorphBrush();
    testPolygroupsAndSelectionSets();
    if (g_failures > 0) {
        std::cerr << g_failures << " parity_v5 test failure(s)\n";
        return 1;
    }
    std::cout << "All Phase 5 parity tests passed.\n";
    return 0;
}
