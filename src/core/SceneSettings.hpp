#pragma once

#include "core/Vec3.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace sculptforge {

enum class MaterialPreset {
    SculptorClay,
    MatteWax,
    BrushedMetal,
    CeramicGloss,
    Chalk,
};

struct MaterialSettings {
    MaterialPreset preset = MaterialPreset::SculptorClay;
    float roughness = 0.55f;
    float metallic = 0.0f;
    float specularStrength = 0.28f;
    float wrapDiffuse = 0.25f;

    static MaterialSettings fromPreset(MaterialPreset p) noexcept {
        MaterialSettings s;
        s.preset = p;
        switch (p) {
            case MaterialPreset::SculptorClay:
                s.roughness = 0.55f;
                s.metallic = 0.0f;
                s.specularStrength = 0.24f;
                s.wrapDiffuse = 0.25f;
                break;
            case MaterialPreset::MatteWax:
                s.roughness = 0.68f;
                s.metallic = 0.0f;
                s.specularStrength = 0.18f;
                s.wrapDiffuse = 0.45f;
                break;
            case MaterialPreset::BrushedMetal:
                s.roughness = 0.30f;
                s.metallic = 0.85f;
                s.specularStrength = 0.78f;
                s.wrapDiffuse = 0.08f;
                break;
            case MaterialPreset::CeramicGloss:
                s.roughness = 0.16f;
                s.metallic = 0.05f;
                s.specularStrength = 0.72f;
                s.wrapDiffuse = 0.18f;
                break;
            case MaterialPreset::Chalk:
                s.roughness = 0.92f;
                s.metallic = 0.0f;
                s.specularStrength = 0.05f;
                s.wrapDiffuse = 0.38f;
                break;
        }
        return s;
    }
};

struct LightingSettings {
    float keyAzimuthDeg = 42.0f;
    float keyElevationDeg = 48.0f;
    float keyIntensity = 0.82f;
    float fillIntensity = 0.28f;
    float rimIntensity = 0.26f;
    float ambientIntensity = 1.0f;
    Vec3 clearColor{0.078f, 0.086f, 0.102f};

    [[nodiscard]] Vec3 keyLightDirection() const noexcept {
        constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;
        const float az = keyAzimuthDeg * kDegToRad;
        const float el = std::clamp(keyElevationDeg, -85.0f, 85.0f) * kDegToRad;
        const float cosEl = std::cos(el);
        return normalizedOrZero(Vec3{
            cosEl * std::sin(az),
            std::sin(el),
            cosEl * std::cos(az),
        });
    }
};

struct CameraBookmark {
    std::string name = "View";
    Vec3 target{0.0f, 0.0f, 0.0f};
    float yaw = 0.55f;
    float pitch = 0.35f;
    float distance = 3.6f;
};

}  // namespace sculptforge
