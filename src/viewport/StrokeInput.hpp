#pragma once

#include "core/Brush.hpp"
#include "core/Mesh.hpp"
#include "core/MeshPicker.hpp"
#include "viewport/Camera.hpp"

#include <optional>

namespace sculptforge {

class StrokeInput {
public:
    void reset() noexcept;

    // Rate- and spacing-limits screen pointer events into world-space stroke samples.
    [[nodiscard]] std::optional<StrokeSample> sampleAt(const Camera& camera,
                                                       const Mesh& mesh,
                                                       const MeshPicker& picker,
                                                       float screenX,
                                                       float screenY,
                                                       float pressure,
                                                       double timestampSeconds,
                                                       float brushRadius,
                                                       bool forceEmit = false);

private:
    bool m_hasLastSample = false;
    Vec3 m_lastWorldPos{};
    double m_lastTimestamp = 0.0;
};

}  // namespace sculptforge
