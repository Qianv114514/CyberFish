#include "cyberfish/flow_field.hpp"

#include <algorithm>
#include <cmath>

namespace cyberfish {

FlowField::FlowField(float width, float height, std::size_t columns, std::size_t rows)
    : width_(std::max(1.0F, width)), height_(std::max(1.0F, height)),
      columns_(std::max<std::size_t>(2, columns)), rows_(std::max<std::size_t>(2, rows)),
      velocity_(columns_ * rows_) {}

void FlowField::setTilt(Vec2 tilt) noexcept {
    if (!tilt.isFinite()) return;
    tilt_ = tilt.limited(1.0F);
}

void FlowField::addImpulse(Vec2 position, Vec2 velocity, float radius) noexcept {
    if (!position.isFinite() || !velocity.isFinite() || !std::isfinite(radius) || radius <= 0.0F) return;
    const float radiusSquared = radius * radius;
    for (std::size_t y = 0; y < rows_; ++y) {
        for (std::size_t x = 0; x < columns_; ++x) {
            const Vec2 cellPosition{(static_cast<float>(x) + 0.5F) * width_ / static_cast<float>(columns_),
                                    (static_cast<float>(y) + 0.5F) * height_ / static_cast<float>(rows_)};
            const float distanceSquared = (cellPosition - position).lengthSquared();
            if (distanceSquared >= radiusSquared) continue;
            const float falloff = 1.0F - distanceSquared / radiusSquared;
            velocity_[index(x, y)] += velocity * (falloff * falloff);
        }
    }
}

void FlowField::step(double deltaSeconds, Vec2 backgroundDrift) noexcept {
    if (!std::isfinite(deltaSeconds) || deltaSeconds <= 0.0) return;
    const float dt = static_cast<float>(std::min(deltaSeconds, 0.1));
    const float decay = std::exp(-damping_ * dt);
    const Vec2 drift = backgroundDrift.isFinite() ? backgroundDrift.limited(1.0F) : Vec2{};
    const Vec2 push = (tilt_ + drift) * (tiltAcceleration_ * dt);
    for (Vec2& velocity : velocity_) {
        velocity = (velocity * decay + push).limited(220.0F);
    }
}

Vec2 FlowField::sample(Vec2 position) const noexcept {
    if (!position.isFinite()) return {};
    const float fx = std::clamp(position.x / width_ * static_cast<float>(columns_) - 0.5F,
                                0.0F, static_cast<float>(columns_ - 1));
    const float fy = std::clamp(position.y / height_ * static_cast<float>(rows_) - 0.5F,
                                0.0F, static_cast<float>(rows_ - 1));
    const auto x0 = static_cast<std::size_t>(fx);
    const auto y0 = static_cast<std::size_t>(fy);
    const auto x1 = std::min(columns_ - 1, x0 + 1);
    const auto y1 = std::min(rows_ - 1, y0 + 1);
    const float tx = fx - static_cast<float>(x0);
    const float ty = fy - static_cast<float>(y0);
    const Vec2 top = velocity_[index(x0, y0)] * (1.0F - tx) + velocity_[index(x1, y0)] * tx;
    const Vec2 bottom = velocity_[index(x0, y1)] * (1.0F - tx) + velocity_[index(x1, y1)] * tx;
    return top * (1.0F - ty) + bottom * ty;
}

} // namespace cyberfish
