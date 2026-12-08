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

void testMaskProtectsSculptingAndUndo() {
    Document doc(makeSubdividedSphere(1.0f, 8), "MaskTest");
    const std::vector<Vec3> initialVerts = doc.mesh().vertices;

    // Fully mask the entire mesh via invertMask (since initial mask is 0).
    EXPECT(doc.invertActiveMask(true));
    for (float m : doc.mesh().masks) {
        EXPECT(std::abs(m - 1.0f) < 1e-6f);
    }

    // Attempt to sculpt while fully masked -> must produce zero deformation.
    BrushSettings draw;
    draw.kind = BrushKind::Draw;
    draw.radius = 0.5f;
    draw.strength = 0.8f;
    draw.mirrorX = true;

    StrokeSession session;
    session.begin(doc, draw);
    EXPECT(!session.step(StrokeSample{Vec3{0.0f, 0.0f, 1.0f}, Vec3{0.0f, 0.0f, 1.0f}, 1.0f, 0.01}));
    EXPECT(!session.endAction().has_value());
    for (std::size_t i = 0; i < initialVerts.size(); ++i) {
        EXPECT(doc.mesh().vertices[i] == initialVerts[i]);
    }

    // Clear mask and verify undo restores it.
    EXPECT(doc.clearActiveMask(true));
    for (float m : doc.mesh().masks) {
        EXPECT(m == 0.0f);
    }
    EXPECT(doc.history().undo(doc));
    for (float m : doc.mesh().masks) {
        EXPECT(std::abs(m - 1.0f) < 1e-6f);
    }
}

void testMaskBrushAndBlurAndPolypaint() {
    Document doc(makeSubdividedSphere(1.0f, 8), "PaintTest");

    // Paint mask with mirror-X symmetry.
    BrushSettings maskBrush;
    maskBrush.kind = BrushKind::Mask;
    maskBrush.radius = 0.45f;
    maskBrush.strength = 0.9f;
    maskBrush.mirrorX = true;

    StrokeSession session;
    session.begin(doc, maskBrush);
    const Vec3 p = normalizedOrZero(Vec3{0.4f, 0.0f, 0.9f});
    EXPECT(session.step(StrokeSample{p, p, 1.0f, 0.01}));
    auto maskAction = session.endAction();
    EXPECT(maskAction.has_value());
    EXPECT(doc.history().pushAction(std::move(*maskAction)));

    // Blur mask is undoable and stays in [0, 1].
    EXPECT(doc.blurActiveMask(true));
    for (float m : doc.mesh().masks) {
        EXPECT(m >= 0.0f && m <= 1.0f);
    }

    // Polypaint on unmasked region.
    BrushSettings paintBrush;
    paintBrush.kind = BrushKind::Paint;
    paintBrush.radius = 0.45f;
    paintBrush.strength = 0.9f;
    paintBrush.mirrorX = true;
    paintBrush.paintColor = {0.1f, 0.8f, 0.2f};

    session.begin(doc, paintBrush);
    const Vec3 backP{0.0f, 0.0f, -1.0f};
    EXPECT(session.step(StrokeSample{backP, backP, 1.0f, 0.02}));
    auto colorAction = session.endAction();
    EXPECT(colorAction.has_value());
    EXPECT(doc.history().pushAction(std::move(*colorAction)));

    // Verify at least one vertex moved toward green, then undo restores default clay.
    bool painted = false;
    for (const Vec3& c : doc.mesh().colors) {
        if (c.y > Mesh::kDefaultClayColor.y + 0.02f) {
            painted = true;
            break;
        }
    }
    EXPECT(painted);

    EXPECT(doc.history().undo(doc));
    for (const Vec3& c : doc.mesh().colors) {
        EXPECT(length(c - Mesh::kDefaultClayColor) < 1e-5f);
    }
}

}  // namespace

int main() {
    testMaskProtectsSculptingAndUndo();
    testMaskBrushAndBlurAndPolypaint();
    if (g_failures > 0) {
        std::cerr << g_failures << " mask/paint test failure(s)\n";
        return 1;
    }
    std::cout << "All mask & paint tests passed.\n";
    return 0;
}
