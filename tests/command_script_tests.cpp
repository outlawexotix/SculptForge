#include "core/CommandRegistry.hpp"
#include "core/Document.hpp"
#include "core/SceneSettings.hpp"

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

void testCommandScriptExecution() {
    Document doc;
    MaterialSettings mat;
    LightingSettings light;
    CommandEngine engine(doc, mat, light);

    const std::string script =
        "# Build a procedural scene via documented commands\n"
        "add_primitive torus\n"
        "set_transform 0 1.2 0 15 0 0 1 1 1\n"
        "unwrap_uvs\n"
        "set_preset metal\n"
        "generate_fibers 50 0.25\n";

    const CommandResult res = engine.executeScript(script);
    EXPECT(res.ok);
    EXPECT(res.sceneChanged);
    EXPECT(res.lookChanged);
    EXPECT(doc.subTools().size() == 3u);  // Sphere, Torus, Fibers
    EXPECT(mat.metallic > 0.5f);

    // Unknown command returns error cleanly without crashing.
    const CommandResult bad = engine.executeLine("not_a_real_command");
    EXPECT(!bad.ok);
}

}  // namespace

int main() {
    testCommandScriptExecution();
    if (g_failures > 0) {
        std::cerr << g_failures << " command/script test failure(s)\n";
        return 1;
    }
    std::cout << "All command & script tests passed.\n";
    return 0;
}
