#pragma once

#include "core/Brush.hpp"
#include "core/Mesh.hpp"
#include "core/MeshPicker.hpp"
#include "core/Transform.hpp"
#include "viewport/Camera.hpp"

#include <optional>

namespace sculptforge {

struct PointerKinematics {
    float pressure = 1.0f;
    float tiltXDegrees = 0.0f;
    float tiltYDegrees = 0.0f;
    float rotationDegrees = 0.0f;
    bool isEraser = false;
};

class StrokeInput {
public:
    void reset() noexcept;

    // Rate-, spacing-, and LazyMouse-stabilized screen pointer to subtool-local stroke sample.
    [[nodiscard]] std::optional<StrokeSample> sampleAt(const Camera& camera,
                                                       const Mesh& mesh,
                                                       const Transform& subToolTransform,
                                                       const MeshPicker& picker,
                                                       float screenX,
                                                       float screenY,
                                                       const PointerKinematics& kinematics,
                                                       double timestampSeconds,
                                                       const BrushSettings& brushSettings,
                                                       bool forceEmit = false);

private:
    bool m_hasSmoothedScreen = false;
    float m_smoothedX = 0.0f;
    float m_smoothedY = 0.0f;
    bool m_hasLastSample = false;
    Vec3 m_lastLocalPos{};
    double m_lastTimestamp = 0.0;
};

}  // namespace sculptforge
