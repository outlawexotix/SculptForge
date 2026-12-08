#include "core/FiberGen.hpp"
#include "core/Mesh.hpp"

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

void testFiberGenerationDeterministicAndMaskRespecting() {
    Mesh emitter = makeSubdividedSphere(1.0f, 6);
    FiberSettings s;
    s.maxStrands = 120;
    s.segments = 4;
    s.seed = 1234;

    const Mesh f1 = generateFibers(emitter, s);
    const Mesh f2 = generateFibers(emitter, s);
    EXPECT(!f1.empty());
    EXPECT(f1.vertexCount() == f2.vertexCount());
    EXPECT(f1.triangleCount() == f2.triangleCount());
    for (std::size_t i = 0; i < f1.vertexCount(); ++i) {
        EXPECT(isFinite(f1.vertices[i]));
        EXPECT(f1.vertices[i] == f2.vertices[i]);
    }

    // Fully masked emitter produces zero fibers.
    std::fill(emitter.masks.begin(), emitter.masks.end(), 1.0f);
    const Mesh emptyFibers = generateFibers(emitter, s);
    EXPECT(emptyFibers.empty());
}

}  // namespace

int main() {
    testFiberGenerationDeterministicAndMaskRespecting();
    if (g_failures > 0) {
        std::cerr << g_failures << " fiber test failure(s)\n";
        return 1;
    }
    std::cout << "All fiber tests passed.\n";
    return 0;
}
