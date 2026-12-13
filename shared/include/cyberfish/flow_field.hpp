#pragma once

#include "cyberfish/math.hpp"

#include <cstddef>
#include <vector>

namespace cyberfish {

class FlowField {
public:
    FlowField(float width, float height, std::size_t columns, std::size_t rows);

    void setTilt(Vec2 tilt) noexcept;
    void addImpulse(Vec2 position, Vec2 velocity, float radius) noexcept;
    void step(double deltaSeconds, Vec2 backgroundDrift = {}) noexcept;
    [[nodiscard]] Vec2 sample(Vec2 position) const noexcept;
    [[nodiscard]] std::size_t cellCount() const noexcept { return velocity_.size(); }

private:
    [[nodiscard]] std::size_t index(std::size_t x, std::size_t y) const noexcept { return y * columns_ + x; }

    float width_;
    float height_;
    std::size_t columns_;
    std::size_t rows_;
    Vec2 tilt_{};
    float damping_{1.8F};
    float tiltAcceleration_{100.0F};
    std::vector<Vec2> velocity_;
};

} // namespace cyberfish
