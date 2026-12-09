#pragma once

#include "core/Document.hpp"
#include "core/Transform.hpp"
#include "core/Vec3.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace sculptforge {

// Smoothly rotates unmasked vertices around (pivot, axis) by angleDegrees (undoable).
bool poseRotateUnmasked(Document& document,
                        const Vec3& pivot,
                        const Vec3& axis,
                        float angleDegrees,
                        bool recordUndo = true);

enum class PoseJoint {
    Shoulder,
    Elbow,
    Wrist,
    Hip,
    Knee,
};

// Rotates a local region around a mannequin joint. Side is -1 for left, +1 for right.
// Vertex masks blend the rotation back to the untouched surface.
bool poseRotateJoint(Document& document, PoseJoint joint, int side,
                     float angleDegrees, bool recordUndo = true);

struct Keyframe {
    float timeSeconds = 0.0f;
    std::uint64_t subToolId = 0;
    Transform transform{};
};

class Timeline {
public:
    void setDuration(float seconds) noexcept;
    [[nodiscard]] float duration() const noexcept { return m_duration; }

    void setKeyframe(float timeSeconds, std::uint64_t subToolId, const Transform& transform);
    void clear() noexcept { m_keyframes.clear(); }
    [[nodiscard]] const std::vector<Keyframe>& keyframes() const noexcept { return m_keyframes; }

    [[nodiscard]] std::optional<Transform> evaluate(std::uint64_t subToolId, float timeSeconds) const noexcept;
    bool applyAtTime(Document& document, float timeSeconds) const;

private:
    float m_duration = 5.0f;
    std::vector<Keyframe> m_keyframes;
};

}  // namespace sculptforge
