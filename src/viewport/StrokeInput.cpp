#include "viewport/StrokeInput.hpp"

#include <algorithm>
#include <cmath>

namespace sculptforge {

void StrokeInput::reset() noexcept {
    m_hasSmoothedScreen = false;
    m_smoothedX = 0.0f;
    m_smoothedY = 0.0f;
    m_hasLastSample = false;
    m_lastLocalPos = {};
    m_lastTimestamp = 0.0;
}

std::optional<StrokeSample> StrokeInput::sampleAt(const Camera& camera,
                                                  const Mesh& mesh,
                                                  const Transform& subToolTransform,
                                                  const MeshPicker& picker,
                                                  float screenX,
                                                  float screenY,
                                                  const PointerKinematics& kinematics,
                                                  double timestampSeconds,
                                                  const BrushSettings& brushSettings,
                                                  bool forceEmit) {
    if (!std::isfinite(screenX) || !std::isfinite(screenY) ||
        !std::isfinite(kinematics.pressure) || !std::isfinite(timestampSeconds)) {
        return std::nullopt;
    }

    float evalX = screenX;
    float evalY = screenY;
    if (brushSettings.lazyMouse) {
        const float smoothing = std::clamp(brushSettings.lazySmoothing, 0.0f, 0.92f);
        if (forceEmit || !m_hasSmoothedScreen) {
            m_smoothedX = screenX;
            m_smoothedY = screenY;
            m_hasSmoothedScreen = true;
        } else {
            const float alpha = 1.0f - smoothing;
            m_smoothedX += (screenX - m_smoothedX) * alpha;
            m_smoothedY += (screenY - m_smoothedY) * alpha;
        }
        evalX = m_smoothedX;
        evalY = m_smoothedY;
    } else {
        m_smoothedX = screenX;
        m_smoothedY = screenY;
        m_hasSmoothedScreen = true;
    }

    const float clampedPressure = std::clamp(kinematics.pressure, 0.0f, 1.0f);
    const Ray worldRay = camera.screenRay(evalX, evalY);

    const Mat4 invModel = subToolTransform.toInverseMatrix();
    const Vec3 localOrigin = transformPoint(invModel, worldRay.origin);
    const Vec3 localDir = normalizedOrZero(transformVector(invModel, worldRay.direction));

    const auto hit = picker.pick(mesh, localOrigin, localDir);
    if (!hit.has_value()) {
        return std::nullopt;
    }

    const float minSpacing = std::max(1e-4f, brushSettings.radius * 0.18f);
    constexpr double kMinIntervalSeconds = 0.004;

    if (!forceEmit && m_hasLastSample) {
        const float dist = length(hit->position - m_lastLocalPos);
        const double dt = timestampSeconds - m_lastTimestamp;
        if (dist < minSpacing && dt < kMinIntervalSeconds) {
            return std::nullopt;
        }
        if (dist < minSpacing * 0.35f) {
            return std::nullopt;
        }
    }

    m_hasLastSample = true;
    m_lastLocalPos = hit->position;
    m_lastTimestamp = timestampSeconds;
    return StrokeSample{
        hit->position,
        hit->normal,
        clampedPressure,
        timestampSeconds,
        std::isfinite(kinematics.tiltXDegrees) ? kinematics.tiltXDegrees : 0.0f,
        std::isfinite(kinematics.tiltYDegrees) ? kinematics.tiltYDegrees : 0.0f,
        std::isfinite(kinematics.rotationDegrees) ? kinematics.rotationDegrees : 0.0f,
        kinematics.isEraser,
    };
}

}  // namespace sculptforge
