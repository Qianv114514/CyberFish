#pragma once

#include <algorithm>
#include <cmath>

namespace cyberfish {

struct Vec2 {
    float x{};
    float y{};

    constexpr Vec2 operator+(Vec2 other) const noexcept { return {x + other.x, y + other.y}; }
    constexpr Vec2 operator-(Vec2 other) const noexcept { return {x - other.x, y - other.y}; }
    constexpr Vec2 operator*(float scalar) const noexcept { return {x * scalar, y * scalar}; }
    constexpr Vec2 operator/(float scalar) const noexcept { return {x / scalar, y / scalar}; }
    constexpr Vec2& operator+=(Vec2 other) noexcept { x += other.x; y += other.y; return *this; }

    [[nodiscard]] float lengthSquared() const noexcept { return x * x + y * y; }
    [[nodiscard]] float length() const noexcept { return std::sqrt(lengthSquared()); }
    [[nodiscard]] Vec2 normalized() const noexcept {
        const float magnitude = length();
        return magnitude > 0.0F ? *this / magnitude : Vec2{};
    }
    [[nodiscard]] Vec2 limited(float maximum) const noexcept {
        const float squared = lengthSquared();
        if (maximum <= 0.0F) return {};
        if (squared <= maximum * maximum) return *this;
        return normalized() * maximum;
    }
    [[nodiscard]] bool isFinite() const noexcept { return std::isfinite(x) && std::isfinite(y); }
};

constexpr Vec2 operator*(float scalar, Vec2 value) noexcept { return value * scalar; }

[[nodiscard]] inline float distance(Vec2 a, Vec2 b) noexcept { return (a - b).length(); }

} // namespace cyberfish
