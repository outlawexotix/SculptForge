#pragma once

#include "core/Vec3.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace sculptforge {

struct Mat4 {
    // Row-major 4x4 matrix; vectors are treated as row vectors: v' = v * M.
    std::array<float, 16> m{};

    static constexpr Mat4 identity() noexcept {
        Mat4 r{};
        r.m[0] = 1.0f;
        r.m[5] = 1.0f;
        r.m[10] = 1.0f;
        r.m[15] = 1.0f;
        return r;
    }

    static constexpr Mat4 translation(const Vec3& t) noexcept {
        Mat4 r = identity();
        r.m[12] = t.x;
        r.m[13] = t.y;
        r.m[14] = t.z;
        return r;
    }

    static constexpr Mat4 scaling(const Vec3& s) noexcept {
        Mat4 r{};
        r.m[0] = s.x;
        r.m[5] = s.y;
        r.m[10] = s.z;
        r.m[15] = 1.0f;
        return r;
    }

    static inline Mat4 rotationX(float radians) noexcept {
        const float c = std::cos(radians);
        const float s = std::sin(radians);
        Mat4 r = identity();
        r.m[5] = c;
        r.m[6] = s;
        r.m[9] = -s;
        r.m[10] = c;
        return r;
    }

    static inline Mat4 rotationY(float radians) noexcept {
        const float c = std::cos(radians);
        const float s = std::sin(radians);
        Mat4 r = identity();
        r.m[0] = c;
        r.m[2] = -s;
        r.m[8] = s;
        r.m[10] = c;
        return r;
    }

    static inline Mat4 rotationZ(float radians) noexcept {
        const float c = std::cos(radians);
        const float s = std::sin(radians);
        Mat4 r = identity();
        r.m[0] = c;
        r.m[1] = s;
        r.m[4] = -s;
        r.m[5] = c;
        return r;
    }
};

constexpr Mat4 operator*(const Mat4& a, const Mat4& b) noexcept {
    Mat4 r{};
    for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 4; ++col) {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k) {
                sum += a.m[row * 4 + k] * b.m[k * 4 + col];
            }
            r.m[row * 4 + col] = sum;
        }
    }
    return r;
}

constexpr Vec3 transformPoint(const Mat4& m, const Vec3& p) noexcept {
    return {
        p.x * m.m[0] + p.y * m.m[4] + p.z * m.m[8] + m.m[12],
        p.x * m.m[1] + p.y * m.m[5] + p.z * m.m[9] + m.m[13],
        p.x * m.m[2] + p.y * m.m[6] + p.z * m.m[10] + m.m[14],
    };
}

constexpr Vec3 transformVector(const Mat4& m, const Vec3& v) noexcept {
    return {
        v.x * m.m[0] + v.y * m.m[4] + v.z * m.m[8],
        v.x * m.m[1] + v.y * m.m[5] + v.z * m.m[9],
        v.x * m.m[2] + v.y * m.m[6] + v.z * m.m[10],
    };
}

struct Transform {
    Vec3 position{0.0f, 0.0f, 0.0f};
    Vec3 rotationDegrees{0.0f, 0.0f, 0.0f};
    Vec3 scale{1.0f, 1.0f, 1.0f};

    constexpr bool operator==(const Transform& rhs) const noexcept = default;

    [[nodiscard]] bool isFinite() const noexcept {
        return sculptforge::isFinite(position) &&
               sculptforge::isFinite(rotationDegrees) &&
               sculptforge::isFinite(scale);
    }

    [[nodiscard]] Mat4 toMatrix() const noexcept {
        constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;
        const Vec3 safeScale{
            std::abs(scale.x) < 1e-4f ? (scale.x < 0.0f ? -1e-4f : 1e-4f) : scale.x,
            std::abs(scale.y) < 1e-4f ? (scale.y < 0.0f ? -1e-4f : 1e-4f) : scale.y,
            std::abs(scale.z) < 1e-4f ? (scale.z < 0.0f ? -1e-4f : 1e-4f) : scale.z,
        };
        return Mat4::scaling(safeScale) *
               Mat4::rotationX(rotationDegrees.x * kDegToRad) *
               Mat4::rotationY(rotationDegrees.y * kDegToRad) *
               Mat4::rotationZ(rotationDegrees.z * kDegToRad) *
               Mat4::translation(position);
    }

    [[nodiscard]] Mat4 toInverseMatrix() const noexcept {
        constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;
        const Vec3 invScale{
            1.0f / (std::abs(scale.x) < 1e-4f ? (scale.x < 0.0f ? -1e-4f : 1e-4f) : scale.x),
            1.0f / (std::abs(scale.y) < 1e-4f ? (scale.y < 0.0f ? -1e-4f : 1e-4f) : scale.y),
            1.0f / (std::abs(scale.z) < 1e-4f ? (scale.z < 0.0f ? -1e-4f : 1e-4f) : scale.z),
        };
        return Mat4::translation(-position) *
               Mat4::rotationZ(-rotationDegrees.z * kDegToRad) *
               Mat4::rotationY(-rotationDegrees.y * kDegToRad) *
               Mat4::rotationX(-rotationDegrees.x * kDegToRad) *
               Mat4::scaling(invScale);
    }

    [[nodiscard]] Aabb transformBounds(const Aabb& localBounds) const noexcept {
        if (!localBounds.valid) {
            return {};
        }
        const Mat4 m = toMatrix();
        Aabb world;
        for (int ix = 0; ix < 2; ++ix) {
            for (int iy = 0; iy < 2; ++iy) {
                for (int iz = 0; iz < 2; ++iz) {
                    const Vec3 corner{
                        ix == 0 ? localBounds.min.x : localBounds.max.x,
                        iy == 0 ? localBounds.min.y : localBounds.max.y,
                        iz == 0 ? localBounds.min.z : localBounds.max.z,
                    };
                    world.expand(transformPoint(m, corner));
                }
            }
        }
        return world;
    }
};

}  // namespace sculptforge
