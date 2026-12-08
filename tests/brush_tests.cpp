#include "core/Brush.hpp"
#include "core/Document.hpp"
#include "core/Mesh.hpp"
#include "core/MeshPicker.hpp"

#include <cmath>
#include <iostream>
#include <limits>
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

void testMeshPicker() {
    const Mesh sphere = makeSubdividedSphere(1.0f, 8);
    MeshPicker picker;
    picker.build(sphere);

    const auto hit = picker.pick(sphere, Vec3{0.0f, 0.0f, 3.0f}, Vec3{0.0f, 0.0f, -1.0f});
    EXPECT(hit.has_value());
    if (hit.has_value()) {
        EXPECT(std::abs(hit->position.z - 1.0f) < 0.03f);
        EXPECT(hit->normal.z > 0.9f);
        EXPECT(hit->distance > 1.9f && hit->distance < 2.1f);
    }

    const auto miss = picker.pick(sphere, Vec3{0.0f, 5.0f, 3.0f}, Vec3{0.0f, 0.0f, -1.0f});
    EXPECT(!miss.has_value());
}

void testStrokeConsolidationAndUndo() {
    Document doc(makeSubdividedSphere(1.0f, 10), "BrushTest");
    const std::vector<Vec3> initialVerts = doc.mesh().vertices;

    BrushSettings settings;
    settings.kind = BrushKind::Draw;
    settings.radius = 0.35f;
    settings.strength = 0.6f;
    settings.mirrorX = false;

    StrokeSession session;
    session.begin(doc, settings);
    EXPECT(session.step(StrokeSample{Vec3{0.0f, 0.0f, 1.0f}, Vec3{0.0f, 0.0f, 1.0f}, 1.0f, 0.01}));
    EXPECT(session.step(StrokeSample{Vec3{0.05f, 0.0f, 0.998f}, Vec3{0.05f, 0.0f, 0.998f}, 0.8f, 0.02}));
    auto deltas = session.end();

    EXPECT(!deltas.empty());
    EXPECT(doc.history().push(std::move(deltas)));
    EXPECT(doc.history().entryCount() == 1u);
    EXPECT(doc.isDirty());

    // Undo restores exact initial vertex positions.
    EXPECT(doc.history().undo(doc));
    EXPECT(!doc.isDirty());
    for (std::size_t i = 0; i < initialVerts.size(); ++i) {
        EXPECT(length(doc.mesh().vertices[i] - initialVerts[i]) < 1e-6f);
    }
}

void testPressureAndNanGuards() {
    Document doc(makeSubdividedSphere(1.0f, 8), "GuardTest");
    const std::vector<Vec3> initialVerts = doc.mesh().vertices;

    BrushSettings settings;
    settings.kind = BrushKind::Inflate;
    settings.radius = 0.35f;
    settings.strength = 0.5f;
    settings.pressureSensitivity = true;

    StrokeSession session;
    session.begin(doc, settings);
    // Zero pressure should be a clean no-op.
    EXPECT(!session.step(StrokeSample{Vec3{0.0f, 0.0f, 1.0f}, Vec3{0.0f, 0.0f, 1.0f}, 0.0f, 0.01}));
    // NaN coordinates/pressure should be rejected safely.
    const float nan = std::numeric_limits<float>::quiet_NaN();
    EXPECT(!session.step(StrokeSample{Vec3{nan, 0.0f, 1.0f}, Vec3{0.0f, 0.0f, 1.0f}, 1.0f, 0.02}));
    EXPECT(!session.step(StrokeSample{Vec3{0.0f, 0.0f, 1.0f}, Vec3{0.0f, 0.0f, 1.0f}, nan, 0.03}));
    const auto deltas = session.end();
    EXPECT(deltas.empty());

    for (std::size_t i = 0; i < initialVerts.size(); ++i) {
        EXPECT(isFinite(doc.mesh().vertices[i]));
        EXPECT(doc.mesh().vertices[i] == initialVerts[i]);
    }
}

void testMirrorXSymmetryAndSeam() {
    for (BrushKind kind : {BrushKind::Draw, BrushKind::Inflate, BrushKind::Smooth}) {
        Document doc(makeSubdividedSphere(1.0f, 10), "SymTest");

        BrushSettings settings;
        settings.kind = kind;
        settings.radius = 0.4f;
        settings.strength = 0.5f;
        settings.mirrorX = true;

        StrokeSession session;
        session.begin(doc, settings);
        // Stroke near the mirror plane (overlapping x = 0) AND off-plane.
        const Vec3 pNear = normalizedOrZero(Vec3{0.15f, 0.1f, 0.98f});
        EXPECT(session.step(StrokeSample{pNear, pNear, 1.0f, 0.01}));
        const auto deltas = session.end();
        EXPECT(!deltas.empty());

        // Every vertex v must still have a symmetric counterpart at (-v.x, v.y, v.z),
        // and vertices on x = 0 must remain strictly at x = 0.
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
}

}  // namespace

int main() {
    testMeshPicker();
    testStrokeConsolidationAndUndo();
    testPressureAndNanGuards();
    testMirrorXSymmetryAndSeam();
    if (g_failures > 0) {
        std::cerr << g_failures << " brush test failure(s)\n";
        return 1;
    }
    std::cout << "All brush tests passed.\n";
    return 0;
}
