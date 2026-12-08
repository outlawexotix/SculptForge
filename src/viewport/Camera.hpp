#pragma once

#include "core/SceneSettings.hpp"
#include "core/Transform.hpp"
#include "core/Vec3.hpp"

#include <cstdint>
#include <string>

namespace sculptforge {

struct Ray {
    Vec3 origin{};
    Vec3 direction{0.0f, 0.0f, -1.0f};
};

class Camera {
public:
    Camera() = default;

    void setViewportSize(std::uint32_t width, std::uint32_t height) noexcept;
    void orbit(float deltaYawRadians, float deltaPitchRadians) noexcept;
    void pan(float deltaPixelsX, float deltaPixelsY) noexcept;
    void zoom(float wheelDeltaSteps) noexcept;
    void frameBounds(const Aabb& bounds) noexcept;
    void setOrientation(float yawRadians, float pitchRadians) noexcept;
    void applyBookmark(const CameraBookmark& bookmark) noexcept;
    [[nodiscard]] CameraBookmark toBookmark(std::string name) const;

    [[nodiscard]] Vec3 position() const noexcept;
    [[nodiscard]] Vec3 target() const noexcept { return m_target; }
    [[nodiscard]] float distance() const noexcept { return m_distance; }
    [[nodiscard]] float yaw() const noexcept { return m_yaw; }
    [[nodiscard]] float pitch() const noexcept { return m_pitch; }
    [[nodiscard]] std::uint32_t viewportWidth() const noexcept { return m_viewportWidth; }
    [[nodiscard]] std::uint32_t viewportHeight() const noexcept { return m_viewportHeight; }

    [[nodiscard]] Mat4 viewMatrix() const noexcept;
    [[nodiscard]] Mat4 projectionMatrix() const noexcept;
    [[nodiscard]] Mat4 viewProjectionMatrix() const noexcept;

    // Converts viewport coordinates (0..width, 0..height, top-left origin) to a world-space ray.
    [[nodiscard]] Ray screenRay(float x, float y) const noexcept;

private:
    Vec3 m_target{0.0f, 0.0f, 0.0f};
    float m_yaw = 0.55f;
    float m_pitch = 0.35f;
    float m_distance = 3.6f;
    float m_fovYDegrees = 42.0f;
    float m_nearPlane = 0.02f;
    float m_farPlane = 500.0f;
    std::uint32_t m_viewportWidth = 1280;
    std::uint32_t m_viewportHeight = 800;
};

}  // namespace sculptforge
