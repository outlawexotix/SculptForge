#include "core/Brush.hpp"
#include "core/Document.hpp"
#include "core/Mesh.hpp"

#include <cmath>
#include <iostream>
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

void testNonDestructiveLayerEvalAndBake() {
    Document doc(makeSubdividedSphere(1.0f, 8), "LayerTest");
    const std::vector<Vec3> baseVerts = doc.mesh().vertices;

    EXPECT(doc.addLayer("Wrinkles", true) != 0);
    EXPECT(doc.activeSubTool().layers.size() == 1u);
    EXPECT(doc.activeSubTool().activeLayerIndex == 0u);

    // Sculpt into active layer.
    BrushSettings draw;
    draw.kind = BrushKind::Draw;
    draw.radius = 0.4f;
    draw.strength = 0.7f;
    draw.mirrorX = false;

    StrokeSession session;
    session.begin(doc, draw);
    const Vec3 p{0.0f, 0.0f, 1.0f};
    EXPECT(session.step(StrokeSample{p, p, 1.0f, 0.01}));
    auto action = session.endAction();
    EXPECT(action.has_value());
    EXPECT(doc.history().pushAction(std::move(*action)));

    const std::vector<Vec3> sculptedAt1 = doc.mesh().vertices;
    bool changed = false;
    for (std::size_t i = 0; i < baseVerts.size(); ++i) {
        if (length(sculptedAt1[i] - baseVerts[i]) > 1e-4f) {
            changed = true;
            break;
        }
    }
    EXPECT(changed);

    // Hide layer -> mesh returns exactly to base vertices.
    EXPECT(doc.setLayerVisible(0, false));
    for (std::size_t i = 0; i < baseVerts.size(); ++i) {
        EXPECT(length(doc.mesh().vertices[i] - baseVerts[i]) < 1e-5f);
    }

    // Show layer at 0.5 intensity -> displacement is halved.
    EXPECT(doc.setLayerVisible(0, true));
    EXPECT(doc.setLayerIntensity(0, 0.5f));
    for (std::size_t i = 0; i < baseVerts.size(); ++i) {
        const Vec3 expected = baseVerts[i] + (sculptedAt1[i] - baseVerts[i]) * 0.5f;
        EXPECT(length(doc.mesh().vertices[i] - expected) < 1e-4f);
    }

    // Bake layers -> collapses into base geometry with 0 remaining layers, and is undoable.
    const std::vector<Vec3> bakedExpected = doc.mesh().vertices;
    EXPECT(doc.bakeAllLayers(true));
    EXPECT(doc.activeSubTool().layers.empty());
    for (std::size_t i = 0; i < baseVerts.size(); ++i) {
        EXPECT(length(doc.mesh().vertices[i] - bakedExpected[i]) < 1e-5f);
    }

    EXPECT(doc.history().undo(doc));
    EXPECT(doc.activeSubTool().layers.size() == 1u);
}

}  // namespace

int main() {
    testNonDestructiveLayerEvalAndBake();
    if (g_failures > 0) {
        std::cerr << g_failures << " layer test failure(s)\n";
        return 1;
    }
    std::cout << "All layer tests passed.\n";
    return 0;
}
