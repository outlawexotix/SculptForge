#pragma once

#include <algorithm>
#include <cmath>
#include <limits>

namespace sculptforge {

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    constexpr Vec3() = default;
    constexpr Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}

    constexpr Vec3 operator+(const Vec3& rhs) const noexcept {
        return {x + rhs.x, y + rhs.y, z + rhs.z};
    }
    constexpr Vec3 operator-(const Vec3& rhs) const noexcept {
        return {x - rhs.x, y - rhs.y, z - rhs.z};
    }
    constexpr Vec3 operator-() const noexcept {
        return {-x, -y, -z};
    }
    constexpr Vec3 operator*(float s) const noexcept {
        return {x * s, y * s, z * s};
    }
    constexpr Vec3 operator/(float s) const noexcept {
        return {x / s, y / s, z / s};
    }

    constexpr Vec3& operator+=(const Vec3& rhs) noexcept {
        x += rhs.x;
        y += rhs.y;
        z += rhs.z;
        return *this;
    }
    constexpr Vec3& operator-=(const Vec3& rhs) noexcept {
        x -= rhs.x;
        y -= rhs.y;
        z -= rhs.z;
        return *this;
    }
    constexpr Vec3& operator*=(float s) noexcept {
        x *= s;
        y *= s;
        z *= s;
        return *this;
    }

    constexpr bool operator==(const Vec3& rhs) const noexcept = default;
};

constexpr Vec3 operator*(float s, const Vec3& v) noexcept {
    return v * s;
}

constexpr float dot(const Vec3& a, const Vec3& b) noexcept {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

constexpr Vec3 cross(const Vec3& a, const Vec3& b) noexcept {
    return {
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x,
    };
}

constexpr float lengthSq(const Vec3& v) noexcept {
    return dot(v, v);
}

inline float length(const Vec3& v) noexcept {
    return std::sqrt(lengthSq(v));
}

inline bool isFinite(const Vec3& v) noexcept {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

inline Vec3 normalizedOrZero(const Vec3& v, float epsilon = 1e-8f) noexcept {
    const float lenSq = lengthSq(v);
    if (!std::isfinite(lenSq) || lenSq <= epsilon * epsilon) {
        return {};
    }
    const float invLen = 1.0f / std::sqrt(lenSq);
    return {v.x * invLen, v.y * invLen, v.z * invLen};
}

struct Aabb {
    Vec3 min{
        std::numeric_limits<float>::infinity(),
        std::numeric_limits<float>::infinity(),
        std::numeric_limits<float>::infinity(),
    };
    Vec3 max{
        -std::numeric_limits<float>::infinity(),
        -std::numeric_limits<float>::infinity(),
        -std::numeric_limits<float>::infinity(),
    };
    bool valid = false;

    void reset() noexcept {
        min = {
            std::numeric_limits<float>::infinity(),
            std::numeric_limits<float>::infinity(),
            std::numeric_limits<float>::infinity(),
        };
        max = {
            -std::numeric_limits<float>::infinity(),
            -std::numeric_limits<float>::infinity(),
            -std::numeric_limits<float>::infinity(),
        };
        valid = false;
    }

    void expand(const Vec3& p) noexcept {
        if (!isFinite(p)) {
            return;
        }
        if (!valid) {
            min = p;
            max = p;
            valid = true;
            return;
        }
        min.x = std::min(min.x, p.x);
        min.y = std::min(min.y, p.y);
        min.z = std::min(min.z, p.z);
        max.x = std::max(max.x, p.x);
        max.y = std::max(max.y, p.y);
        max.z = std::max(max.z, p.z);
    }

    [[nodiscard]] Vec3 center() const noexcept {
        if (!valid) {
            return {};
        }
        return (min + max) * 0.5f;
    }

    [[nodiscard]] float radius() const noexcept {
        if (!valid) {
            return 0.0f;
        }
        return length(max - min) * 0.5f;
    }
};

}  // namespace sculptforge
