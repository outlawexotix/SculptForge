#include "core/SceneSettings.hpp"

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

void testMaterialPresetsAndLighting() {
    const auto clay = MaterialSettings::fromPreset(MaterialPreset::SculptorClay);
    const auto metal = MaterialSettings::fromPreset(MaterialPreset::BrushedMetal);
    const auto chalk = MaterialSettings::fromPreset(MaterialPreset::Chalk);

    EXPECT(metal.metallic > clay.metallic);
    EXPECT(metal.roughness < clay.roughness);
    EXPECT(chalk.roughness > clay.roughness);

    LightingSettings light;
    light.keyAzimuthDeg = 0.0f;
    light.keyElevationDeg = 0.0f;
    const Vec3 d0 = light.keyLightDirection();
    EXPECT(std::abs(length(d0) - 1.0f) < 1e-5f);
    EXPECT(std::abs(d0.z - 1.0f) < 1e-5f);

    light.keyElevationDeg = 90.0f;  // Clamped safely to 85 deg
    const Vec3 dTop = light.keyLightDirection();
    EXPECT(isFinite(dTop));
    EXPECT(dTop.y > 0.99f);
}

}  // namespace

int main() {
    testMaterialPresetsAndLighting();
    if (g_failures > 0) {
        std::cerr << g_failures << " scene settings test failure(s)\n";
        return 1;
    }
    std::cout << "All scene settings tests passed.\n";
    return 0;
}
