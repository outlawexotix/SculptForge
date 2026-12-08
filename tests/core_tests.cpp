#include "core/Document.hpp"
#include "core/Mesh.hpp"
#include "core/MeshTopology.hpp"
#include "core/UndoHistory.hpp"
#include "core/Vec3.hpp"

#include <cmath>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

namespace {

using namespace sculptforge;

int g_failures = 0;

void expect(bool condition, const char* expr, int line) {
    if (!condition) {
        std::cerr << "FAIL line " << line << ": " << expr << '\n';
        ++g_failures;
    }
}

#define EXPECT(cond) expect((cond), #cond, __LINE__)

void testVec3() {
    const Vec3 a{1.0f, 2.0f, 3.0f};
    const Vec3 b{4.0f, -5.0f, 6.0f};
    EXPECT((a + b) == Vec3(5.0f, -3.0f, 9.0f));
    EXPECT((b - a) == Vec3(3.0f, -7.0f, 3.0f));
    EXPECT(std::abs(dot(a, b) - 12.0f) < 1e-5f);

    const Vec3 c = cross(Vec3{1.0f, 0.0f, 0.0f}, Vec3{0.0f, 1.0f, 0.0f});
    EXPECT(c == Vec3(0.0f, 0.0f, 1.0f));

    const Vec3 z = normalizedOrZero(Vec3{0.0f, 0.0f, 0.0f});
    EXPECT(z == Vec3(0.0f, 0.0f, 0.0f));

    const Vec3 n = normalizedOrZero(Vec3{0.0f, 3.0f, 4.0f});
    EXPECT(std::abs(length(n) - 1.0f) < 1e-5f);

    EXPECT(isFinite(a));
    EXPECT(!isFinite(Vec3{std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f}));
    EXPECT(!isFinite(Vec3{0.0f, std::numeric_limits<float>::infinity(), 0.0f}));
}

void testSubdividedSphere() {
    const Mesh sphere = makeSubdividedSphere(2.0f, 8);
    // 6 faces * N^2 + 2 unique vertices on a subdivided cube
    EXPECT(sphere.vertexCount() == 6u * 8u * 8u + 2u);
    EXPECT(sphere.triangleCount() == 6u * 8u * 8u * 2u);
    EXPECT(sphere.normals.size() == sphere.vertexCount());
    EXPECT(sphere.adjacency.size() == sphere.vertexCount());
    EXPECT(sphere.bounds.valid);

    // Every vertex should lie on the sphere of radius 2.0 and have an outward normal.
    for (std::size_t i = 0; i < sphere.vertexCount(); ++i) {
        const Vec3& v = sphere.vertices[i];
        const Vec3& n = sphere.normals[i];
        EXPECT(isFinite(v));
        EXPECT(std::abs(length(v) - 2.0f) < 1e-3f);
        EXPECT(dot(n, normalizedOrZero(v)) > 0.95f);

        // Verify adjacency is sorted, unique, non-empty, and never self-referential.
        const auto& adj = sphere.adjacency[i];
        EXPECT(adj.size() >= 3u);
        for (std::size_t j = 0; j < adj.size(); ++j) {
            EXPECT(adj[j] != i);
            EXPECT(adj[j] < sphere.vertexCount());
            if (j > 0) {
                EXPECT(adj[j - 1] < adj[j]);
            }
        }
    }

    // Verify exact X-symmetry: every vertex v has a matching vertex at (-v.x, v.y, v.z).
    for (const Vec3& v : sphere.vertices) {
        const Vec3 mirror{-v.x, v.y, v.z};
        bool found = false;
        for (const Vec3& candidate : sphere.vertices) {
            if (length(candidate - mirror) < 1e-4f) {
                found = true;
                break;
            }
        }
        EXPECT(found);
    }
}

void testUndoHistoryAndDirtyState() {
    Document doc(makeSubdividedSphere(1.0f, 4), "TestSphere");
    EXPECT(!doc.isDirty());
    EXPECT(!doc.history().canUndo());
    EXPECT(!doc.history().canRedo());

    // Empty / no-op / NaN deltas are rejected.
    EXPECT(!doc.history().push({}));
    EXPECT(!doc.history().push({VertexDelta{0, doc.mesh().vertices[0], doc.mesh().vertices[0]}}));
    EXPECT(!doc.history().push({VertexDelta{
        0,
        doc.mesh().vertices[0],
        Vec3{std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f},
    }}));
    EXPECT(!doc.isDirty());

    const Vec3 orig0 = doc.mesh().vertices[0];
    const Vec3 step1 = orig0 + Vec3{0.25f, 0.0f, 0.0f};
    const Vec3 step2 = step1 + Vec3{0.0f, 0.5f, 0.0f};

    doc.mesh().vertices[0] = step1;
    EXPECT(doc.history().push({VertexDelta{0, orig0, step1}}));
    EXPECT(doc.isDirty());
    EXPECT(doc.history().canUndo());

    doc.mesh().vertices[0] = step2;
    EXPECT(doc.history().push({VertexDelta{0, step1, step2}}));
    EXPECT(doc.history().entryCount() == 2u);

    // Undo twice -> returns to initial saved state and clears dirty flag.
    EXPECT(doc.history().undo(doc));
    EXPECT(doc.mesh().vertices[0] == step1);
    EXPECT(doc.isDirty());

    EXPECT(doc.history().undo(doc));
    EXPECT(doc.mesh().vertices[0] == orig0);
    EXPECT(!doc.isDirty());

    // Redo once, mark saved, then push a new edit -> dirty; undo back -> clean.
    EXPECT(doc.history().redo(doc));
    EXPECT(doc.mesh().vertices[0] == step1);
    doc.markSaved();
    EXPECT(!doc.isDirty());

    const Vec3 branchEdit = step1 + Vec3{0.0f, 0.0f, 0.3f};
    doc.mesh().vertices[0] = branchEdit;
    EXPECT(doc.history().push({VertexDelta{0, step1, branchEdit}}));
    EXPECT(doc.isDirty());
    EXPECT(!doc.history().canRedo());

    EXPECT(doc.history().undo(doc));
    EXPECT(!doc.isDirty());

    // Out-of-range delta index is rejected without corrupting mesh.
    const Vec3 snapshot = doc.mesh().vertices[0];
    const std::vector<VertexDelta> badDelta{{999999u, Vec3{}, Vec3{1.0f, 0.0f, 0.0f}}};
    EXPECT(!doc.applyVertexDeltas(badDelta, true));
    EXPECT(doc.mesh().vertices[0] == snapshot);
}

}  // namespace

int main() {
    testVec3();
    testSubdividedSphere();
    testUndoHistoryAndDirtyState();
    if (g_failures > 0) {
        std::cerr << g_failures << " core test failure(s)\n";
        return 1;
    }
    std::cout << "All core tests passed.\n";
    return 0;
}
