#include "viewport/Camera.hpp"

#include <algorithm>
#include <cmath>

namespace sculptforge {

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kMaxPitch = 1.52f;  // ~87 degrees

}  // namespace

void Camera::setViewportSize(std::uint32_t width, std::uint32_t height) noexcept {
    m_viewportWidth = std::max(1u, width);
    m_viewportHeight = std::max(1u, height);
}

void Camera::orbit(float deltaYawRadians, float deltaPitchRadians) noexcept {
    if (!std::isfinite(deltaYawRadians) || !std::isfinite(deltaPitchRadians)) {
        return;
    }
    m_yaw += deltaYawRadians;
    m_pitch = std::clamp(m_pitch + deltaPitchRadians, -kMaxPitch, kMaxPitch);
}

void Camera::pan(float deltaPixelsX, float deltaPixelsY) noexcept {
    if (!std::isfinite(deltaPixelsX) || !std::isfinite(deltaPixelsY)) {
        return;
    }
    const Vec3 eye = position();
    const Vec3 forward = normalizedOrZero(m_target - eye);
    const Vec3 right = normalizedOrZero(cross(forward, Vec3{0.0f, 1.0f, 0.0f}));
    const Vec3 up = normalizedOrZero(cross(right, forward));

    const float fovRad = m_fovYDegrees * (kPi / 180.0f);
    const float worldHeight = 2.0f * m_distance * std::tan(fovRad * 0.5f);
    const float unitsPerPixel = worldHeight / static_cast<float>(std::max(1u, m_viewportHeight));

    m_target -= right * (deltaPixelsX * unitsPerPixel);
    m_target += up * (deltaPixelsY * unitsPerPixel);
}

void Camera::zoom(float wheelDeltaSteps) noexcept {
    if (!std::isfinite(wheelDeltaSteps)) {
        return;
    }
    const float factor = std::pow(0.88f, wheelDeltaSteps);
    m_distance = std::clamp(m_distance * factor, 0.15f, 200.0f);
}

void Camera::frameBounds(const Aabb& bounds) noexcept {
    if (!bounds.valid) {
        m_target = {};
        m_distance = 3.6f;
        return;
    }
    m_target = bounds.center();
    const float radius = std::max(0.05f, bounds.radius());
    const float fovRad = m_fovYDegrees * (kPi / 180.0f);
    m_distance = std::clamp((radius / std::sin(fovRad * 0.5f)) * 1.15f, 0.25f, 200.0f);
}

void Camera::setOrientation(float yawRadians, float pitchRadians) noexcept {
    if (std::isfinite(yawRadians)) {
        m_yaw = yawRadians;
    }
    if (std::isfinite(pitchRadians)) {
        m_pitch = std::clamp(pitchRadians, -kMaxPitch, kMaxPitch);
    }
}

void Camera::applyBookmark(const CameraBookmark& bookmark) noexcept {
    if (isFinite(bookmark.target)) {
        m_target = bookmark.target;
    }
    setOrientation(bookmark.yaw, bookmark.pitch);
    if (std::isfinite(bookmark.distance)) {
        m_distance = std::clamp(bookmark.distance, 0.15f, 200.0f);
    }
}

CameraBookmark Camera::toBookmark(std::string name) const {
    return CameraBookmark{std::move(name), m_target, m_yaw, m_pitch, m_distance};
}

Vec3 Camera::position() const noexcept {
    const float cosPitch = std::cos(m_pitch);
    const Vec3 offset{
        m_distance * cosPitch * std::sin(m_yaw),
        m_distance * std::sin(m_pitch),
        m_distance * cosPitch * std::cos(m_yaw),
    };
    return m_target + offset;
}

Mat4 Camera::viewMatrix() const noexcept {
    const Vec3 eye = position();
    const Vec3 zAxis = normalizedOrZero(eye - m_target);  // Right-handed: camera looks down -Z
    const Vec3 xAxis = normalizedOrZero(cross(Vec3{0.0f, 1.0f, 0.0f}, zAxis));
    const Vec3 yAxis = cross(zAxis, xAxis);

    Mat4 v = Mat4::identity();
    v.m[0] = xAxis.x;
    v.m[1] = yAxis.x;
    v.m[2] = zAxis.x;

    v.m[4] = xAxis.y;
    v.m[5] = yAxis.y;
    v.m[6] = zAxis.y;

    v.m[8] = xAxis.z;
    v.m[9] = yAxis.z;
    v.m[10] = zAxis.z;

    v.m[12] = -dot(xAxis, eye);
    v.m[13] = -dot(yAxis, eye);
    v.m[14] = -dot(zAxis, eye);
    return v;
}

Mat4 Camera::projectionMatrix() const noexcept {
    const float aspect =
        static_cast<float>(std::max(1u, m_viewportWidth)) /
        static_cast<float>(std::max(1u, m_viewportHeight));
    const float fovRad = m_fovYDegrees * (kPi / 180.0f);
    const float yScale = 1.0f / std::tan(fovRad * 0.5f);
    const float xScale = yScale / aspect;
    const float zRange = m_farPlane - m_nearPlane;

    // Right-handed perspective matrix mapping Z to DirectX [0, 1] NDC depth.
    Mat4 p{};
    p.m[0] = xScale;
    p.m[5] = yScale;
    p.m[10] = -m_farPlane / zRange;
    p.m[11] = -1.0f;
    p.m[14] = -(m_nearPlane * m_farPlane) / zRange;
    return p;
}

Mat4 Camera::viewProjectionMatrix() const noexcept {
    return viewMatrix() * projectionMatrix();
}

Ray Camera::screenRay(float x, float y) const noexcept {
    const float w = static_cast<float>(std::max(1u, m_viewportWidth));
    const float h = static_cast<float>(std::max(1u, m_viewportHeight));
    const float ndcX = (2.0f * x / w) - 1.0f;
    const float ndcY = 1.0f - (2.0f * y / h);

    const float aspect = w / h;
    const float fovRad = m_fovYDegrees * (kPi / 180.0f);
    const float tanHalfFov = std::tan(fovRad * 0.5f);

    const Vec3 eye = position();
    const Vec3 forward = normalizedOrZero(m_target - eye);
    const Vec3 right = normalizedOrZero(cross(forward, Vec3{0.0f, 1.0f, 0.0f}));
    const Vec3 up = normalizedOrZero(cross(right, forward));

    const Vec3 dir = normalizedOrZero(
        forward + right * (ndcX * aspect * tanHalfFov) + up * (ndcY * tanHalfFov));
    return Ray{eye, dir};
}

}  // namespace sculptforge
