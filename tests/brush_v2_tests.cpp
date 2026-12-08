#include "core/Alpha.hpp"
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

void testNewBrushFamilies() {
    const std::vector<BrushKind> kinds{
        BrushKind::ClayBuildup,
        BrushKind::Crease,
        BrushKind::Pinch,
        BrushKind::Flatten,
    };

    for (BrushKind kind : kinds) {
        Document doc(makeSubdividedSphere(1.0f, 10), "BrushV2");
        BrushSettings settings;
        settings.kind = kind;
        settings.radius = 0.4f;
        settings.strength = 0.6f;
        settings.mirrorX = true;

        StrokeSession session;
        session.begin(doc, settings);
        const Vec3 p = normalizedOrZero(Vec3{0.25f, 0.1f, 0.96f});
        EXPECT(session.step(StrokeSample{p, p, 1.0f, 0.01}));
        auto action = session.endAction();
        EXPECT(action.has_value());

        for (const Vec3& v : doc.mesh().vertices) {
            EXPECT(isFinite(v));
        }
    }
}

void testMoveBrushAnchorAndSymmetry() {
    Document doc(makeSubdividedSphere(1.0f, 8), "MoveTest");
    BrushSettings settings;
    settings.kind = BrushKind::Move;
    settings.radius = 0.45f;
    settings.strength = 0.8f;
    settings.mirrorX = true;

    StrokeSession session;
    session.begin(doc, settings);
    const Vec3 start = normalizedOrZero(Vec3{0.35f, 0.0f, 0.93f});
    const Vec3 dragged = start + Vec3{0.1f, 0.2f, 0.15f};
    // First step captures anchor; second step moves vertices.
    EXPECT(!session.step(StrokeSample{start, start, 1.0f, 0.01}));
    EXPECT(session.step(StrokeSample{dragged, start, 1.0f, 0.02}));
    auto action = session.endAction();
    EXPECT(action.has_value());

    // Mirror-X symmetry must hold after Move.
    const auto& verts = doc.mesh().vertices;
    for (const Vec3& v : verts) {
        EXPECT(isFinite(v));
        const Vec3 mirror{-v.x, v.y, v.z};
        bool found = false;
        for (const Vec3& cand : verts) {
            if (length(cand - mirror) < 1e-4f) {
                found = true;
                break;
            }
        }
        EXPECT(found);
    }
}

void testAlphaModulation() {
    AlphaMap square;
    square.kind = AlphaKind::Square;
    EXPECT(square.sample(0.0f, 0.0f) > 0.99f);
    EXPECT(square.sample(0.8f, 0.8f) > 0.0f);  // Outside unit circle, inside unit square!
    EXPECT(square.sample(1.1f, 0.0f) == 0.0f);

    AlphaMap custom;
    custom.kind = AlphaKind::CustomImage;
    custom.width = 2;
    custom.height = 2;
    custom.pixels = {0.0f, 1.0f, 0.0f, 1.0f};
    EXPECT(std::abs(custom.sample(-1.0f, 0.0f) - 0.0f) < 1e-5f);
    EXPECT(std::abs(custom.sample(1.0f, 0.0f) - 1.0f) < 1e-5f);
    EXPECT(std::abs(custom.sample(0.0f, 0.0f) - 0.5f) < 1e-5f);
}

void testStylusPressureCurveAndRadiusAndTilt() {
    // Soft gamma (< 1) should displace MORE at 0.5 pressure than firm gamma (> 1).
    Document docSoft(makeSubdividedSphere(1.0f, 8), "SoftPen");
    Document docFirm(makeSubdividedSphere(1.0f, 8), "FirmPen");

    BrushSettings soft;
    soft.kind = BrushKind::Draw;
    soft.radius = 0.45f;
    soft.strength = 0.6f;
    soft.mirrorX = false;
    soft.pressureSensitivity = true;
    soft.pressureAffectsRadius = true;
    soft.pressureGamma = 0.5f;

    BrushSettings firm = soft;
    firm.pressureGamma = 2.0f;

    const Vec3 p{0.0f, 0.0f, 1.0f};
    StrokeSample sample{p, p, 0.5f, 0.01, 25.0f, -15.0f, 0.0f, false};

    StrokeSession s1;
    s1.begin(docSoft, soft);
    EXPECT(s1.step(sample));
    const auto d1 = s1.end();

    StrokeSession s2;
    s2.begin(docFirm, firm);
    EXPECT(s2.step(sample));
    const auto d2 = s2.end();

    // Soft curve affects more vertices (larger effective radius) and displaces further.
    EXPECT(d1.size() >= d2.size());
    float maxDispSoft = 0.0f;
    for (const auto& d : d1) {
        maxDispSoft = std::max(maxDispSoft, length(d.after - d.before));
    }
    float maxDispFirm = 0.0f;
    for (const auto& d : d2) {
        maxDispFirm = std::max(maxDispFirm, length(d.after - d.before));
    }
    EXPECT(maxDispSoft > maxDispFirm);
}

}  // namespace

int main() {
    testNewBrushFamilies();
    testMoveBrushAnchorAndSymmetry();
    testAlphaModulation();
    testStylusPressureCurveAndRadiusAndTilt();
    if (g_failures > 0) {
        std::cerr << g_failures << " brush_v2 test failure(s)\n";
        return 1;
    }
    std::cout << "All brush_v2 tests passed.\n";
    return 0;
}
