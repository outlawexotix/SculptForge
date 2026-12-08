#include "core/Document.hpp"
#include "core/Mesh.hpp"
#include "core/Transform.hpp"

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

void testTransformInverseRoundTrip() {
    Transform t;
    t.position = {1.5f, -2.25f, 0.75f};
    t.rotationDegrees = {30.0f, -45.0f, 60.0f};
    t.scale = {2.0f, 0.5f, 1.25f};

    const Mat4 m = t.toMatrix();
    const Mat4 inv = t.toInverseMatrix();

    const Vec3 p{0.4f, -0.7f, 1.2f};
    const Vec3 world = transformPoint(m, p);
    const Vec3 back = transformPoint(inv, world);
    EXPECT(length(back - p) < 1e-4f);
}

void testSubToolCrudAndUndo() {
    Document doc;
    EXPECT(doc.subTools().size() == 1u);
    EXPECT(!doc.isDirty());

    // Cannot delete the last remaining subtool.
    EXPECT(!doc.removeActiveSubTool(true));
    EXPECT(doc.subTools().size() == 1u);

    // Add a second subtool.
    const std::uint64_t secondId = doc.addSubTool(makeSubdividedSphere(0.5f, 6), "Head", true);
    EXPECT(secondId != 0);
    EXPECT(doc.subTools().size() == 2u);
    EXPECT(doc.activeSubToolIndex() == 1u);
    EXPECT(doc.activeSubTool().name == "Head");
    EXPECT(doc.isDirty());

    // Transform active subtool (undoable).
    Transform moved;
    moved.position = {0.0f, 1.2f, 0.0f};
    moved.scale = {1.5f, 1.5f, 1.5f};
    EXPECT(doc.setActiveSubToolTransform(moved, true));
    EXPECT(doc.activeSubTool().transform == moved);

    // Duplicate active subtool.
    EXPECT(doc.duplicateActiveSubTool(true));
    EXPECT(doc.subTools().size() == 3u);

    // Delete active subtool.
    EXPECT(doc.removeActiveSubTool(true));
    EXPECT(doc.subTools().size() == 2u);

    // Undo Delete -> Duplicate -> Transform -> Add returns cleanly to initial 1-subtool state.
    EXPECT(doc.history().undo(doc));
    EXPECT(doc.subTools().size() == 3u);
    EXPECT(doc.history().undo(doc));
    EXPECT(doc.subTools().size() == 2u);
    EXPECT(doc.history().undo(doc));
    EXPECT(doc.activeSubTool().transform == Transform{});
    EXPECT(doc.history().undo(doc));
    EXPECT(doc.subTools().size() == 1u);
    EXPECT(!doc.isDirty());

    // Redo back up.
    EXPECT(doc.history().redo(doc));
    EXPECT(doc.subTools().size() == 2u);
}

}  // namespace

int main() {
    testTransformInverseRoundTrip();
    testSubToolCrudAndUndo();
    if (g_failures > 0) {
        std::cerr << g_failures << " subtool test failure(s)\n";
        return 1;
    }
    std::cout << "All subtool tests passed.\n";
    return 0;
}
