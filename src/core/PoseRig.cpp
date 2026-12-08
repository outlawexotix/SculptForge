#include "core/PoseRig.hpp"

#include <algorithm>
#include <cmath>

namespace sculptforge {

namespace {

constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;

Vec3 rotateAroundAxis(const Vec3& v, const Vec3& axis, float radians) noexcept {
    const float c = std::cos(radians);
    const float s = std::sin(radians);
    return v * c + cross(axis, v) * s + axis * dot(axis, v) * (1.0f - c);
}

float smoothstep01(float t) noexcept {
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

}  // namespace

bool poseRotateUnmasked(Document& document,
                        const Vec3& pivot,
                        const Vec3& axis,
                        float angleDegrees,
                        bool recordUndo) {
    if (document.subTools().empty() || !isFinite(pivot) || !isFinite(axis) ||
        !std::isfinite(angleDegrees) || std::abs(angleDegrees) < 1e-4f) {
        return false;
    }

    const Vec3 unitAxis = normalizedOrZero(axis);
    if (lengthSq(unitAxis) < 0.5f) {
        return false;
    }

    SubTool& st = document.activeSubTool();
    Mesh& mesh = st.mesh;
    if (mesh.empty()) {
        return false;
    }
    ensureAttributes(mesh);

    const float fullRad = angleDegrees * kDegToRad;
    std::vector<VertexDelta> deltas;
    deltas.reserve(mesh.vertices.size());

    for (std::size_t i = 0; i < mesh.vertices.size(); ++i) {
        const float unmasked = 1.0f - std::clamp(mesh.masks[i], 0.0f, 1.0f);
        if (unmasked <= 1e-5f) {
            continue;
        }
        const Vec3 before = mesh.vertices[i];
        const Vec3 rel = before - pivot;
        const Vec3 rotated = pivot + rotateAroundAxis(rel, unitAxis, fullRad * unmasked);
        if (isFinite(rotated) && rotated != before) {
            mesh.vertices[i] = rotated;
            deltas.push_back(VertexDelta{static_cast<std::uint32_t>(i), before, rotated});
        }
    }

    if (deltas.empty()) {
        return false;
    }

    recomputeBounds(mesh);
    recomputeNormals(mesh);
    document.notifyGeometryChanged();

    if (recordUndo) {
        document.history().push(std::move(deltas), st.id);
    }
    return true;
}

void Timeline::setDuration(float seconds) noexcept {
    if (std::isfinite(seconds)) {
        m_duration = std::clamp(seconds, 0.5f, 300.0f);
    }
}

void Timeline::setKeyframe(float timeSeconds, std::uint64_t subToolId, const Transform& transform) {
    if (!std::isfinite(timeSeconds) || !transform.isFinite()) {
        return;
    }
    const float t = std::clamp(timeSeconds, 0.0f, m_duration);
    for (Keyframe& kf : m_keyframes) {
        if (kf.subToolId == subToolId && std::abs(kf.timeSeconds - t) < 1e-3f) {
            kf.transform = transform;
            return;
        }
    }
    m_keyframes.push_back(Keyframe{t, subToolId, transform});
    std::sort(m_keyframes.begin(), m_keyframes.end(), [](const Keyframe& a, const Keyframe& b) {
        if (a.subToolId != b.subToolId) return a.subToolId < b.subToolId;
        return a.timeSeconds < b.timeSeconds;
    });
}

std::optional<Transform> Timeline::evaluate(std::uint64_t subToolId, float timeSeconds) const noexcept {
    if (!std::isfinite(timeSeconds)) {
        return std::nullopt;
    }
    const Keyframe* prev = nullptr;
    const Keyframe* next = nullptr;

    for (const Keyframe& kf : m_keyframes) {
        if (kf.subToolId != subToolId) {
            continue;
        }
        if (kf.timeSeconds <= timeSeconds) {
            prev = &kf;
        } else {
            next = &kf;
            break;
        }
    }

    if (!prev && !next) {
        return std::nullopt;
    }
    if (!prev) {
        return next->transform;
    }
    if (!next) {
        return prev->transform;
    }

    const float span = next->timeSeconds - prev->timeSeconds;
    const float alpha = (span > 1e-5f) ? smoothstep01((timeSeconds - prev->timeSeconds) / span) : 0.0f;

    Transform out;
    out.position = prev->transform.position + (next->transform.position - prev->transform.position) * alpha;
    out.rotationDegrees =
        prev->transform.rotationDegrees + (next->transform.rotationDegrees - prev->transform.rotationDegrees) * alpha;
    out.scale = prev->transform.scale + (next->transform.scale - prev->transform.scale) * alpha;
    return out;
}

bool Timeline::applyAtTime(Document& document, float timeSeconds) const {
    bool changed = false;
    for (SubTool& st : document.subTools()) {
        if (const auto t = evaluate(st.id, timeSeconds); t.has_value()) {
            if (st.transform != *t) {
                st.transform = *t;
                changed = true;
            }
        }
    }
    if (changed) {
        document.notifyGeometryChanged();
    }
    return changed;
}

}  // namespace sculptforge
