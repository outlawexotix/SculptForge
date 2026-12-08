#include "viewport/StrokeInput.hpp"

#include <algorithm>
#include <cmath>

namespace sculptforge {

void StrokeInput::reset() noexcept {
    m_hasLastSample = false;
    m_lastWorldPos = {};
    m_lastTimestamp = 0.0;
}

std::optional<StrokeSample> StrokeInput::sampleAt(const Camera& camera,
                                                  const Mesh& mesh,
                                                  const MeshPicker& picker,
                                                  float screenX,
                                                  float screenY,
                                                  float pressure,
                                                  double timestampSeconds,
                                                  float brushRadius,
                                                  bool forceEmit) {
    if (!std::isfinite(screenX) || !std::isfinite(screenY) || !std::isfinite(pressure) ||
        !std::isfinite(timestampSeconds)) {
        return std::nullopt;
    }

    const float clampedPressure = std::clamp(pressure, 0.0f, 1.0f);
    const Ray ray = camera.screenRay(screenX, screenY);
    const auto hit = picker.pick(mesh, ray.origin, ray.direction);
    if (!hit.has_value()) {
        return std::nullopt;
    }

    const float minSpacing = std::max(1e-4f, brushRadius * 0.18f);
    constexpr double kMinIntervalSeconds = 0.004;  // Cap at 250 Hz

    if (!forceEmit && m_hasLastSample) {
        const float dist = length(hit->position - m_lastWorldPos);
        const double dt = timestampSeconds - m_lastTimestamp;
        if (dist < minSpacing && dt < kMinIntervalSeconds) {
            return std::nullopt;
        }
        if (dist < minSpacing * 0.35f) {
            return std::nullopt;
        }
    }

    m_hasLastSample = true;
    m_lastWorldPos = hit->position;
    m_lastTimestamp = timestampSeconds;
    return StrokeSample{hit->position, hit->normal, clampedPressure, timestampSeconds};
}

}  // namespace sculptforge
