#include "cyberfish/pic_flip_fluid.hpp"

#include <algorithm>
#include <cmath>

namespace cyberfish {
namespace {

float clampAxis(float value, std::size_t extent) noexcept {
    if (extent <= 2) return 1.0F;
    return std::clamp(value, 1.0F, static_cast<float>(extent - 1));
}

} // namespace

PicFlipFluid::PicFlipFluid(PicFlipConfig config)
    : config_(config), particleCapacity_(std::max<std::size_t>(1, config.maxParticles)) {
    config_.width = std::clamp<std::size_t>(config_.width, 4, 256);
    config_.height = std::clamp<std::size_t>(config_.height, 4, 256);
    config_.gravity = std::max(0.0F, config_.gravity);
    config_.flipRatio = std::clamp(config_.flipRatio, 0.0F, 0.98F);
    particleCapacity_ = std::min<std::size_t>(particleCapacity_, config_.width * config_.height * 8);
    particles_.reserve(particleCapacity_);
    grid_.resize(config_.width * config_.height);
}

bool PicFlipFluid::addParticle(Vec2 position, Vec2 velocity) noexcept {
    if (particles_.size() >= particleCapacity_ || !position.isFinite() || !velocity.isFinite()) return false;
    position.x = std::clamp(position.x, 1.0F, static_cast<float>(config_.width - 1));
    position.y = std::clamp(position.y, 1.0F, static_cast<float>(config_.height - 1));
    particles_.push_back({position, velocity});
    return true;
}

void PicFlipFluid::addImpulse(Vec2 position, Vec2 velocity, float radius) noexcept {
    if (!position.isFinite() || !velocity.isFinite() || !std::isfinite(radius) || radius <= 0.0F) return;
    const float radiusSquared = radius * radius;
    for (LiquidParticle& particle : particles_) {
        const float distanceSquared = (particle.position - position).lengthSquared();
        if (distanceSquared >= radiusSquared) continue;
        const float falloff = 1.0F - distanceSquared / radiusSquared;
        particle.velocity += velocity * falloff;
    }
}

void PicFlipFluid::step(double deltaSeconds) noexcept {
    if (!std::isfinite(deltaSeconds) || deltaSeconds <= 0.0 || particles_.empty()) return;
    const float dt = static_cast<float>(std::min(deltaSeconds, 1.0 / 30.0));
    for (GridCell& cell : grid_) cell = {};

    const auto gridIndex = [this](std::size_t x, std::size_t y) { return y * config_.width + x; };
    for (const LiquidParticle& particle : particles_) {
        const float gx = std::clamp(particle.position.x - 0.5F, 0.0F, static_cast<float>(config_.width - 1));
        const float gy = std::clamp(particle.position.y - 0.5F, 0.0F, static_cast<float>(config_.height - 1));
        const std::size_t x0 = static_cast<std::size_t>(gx);
        const std::size_t y0 = static_cast<std::size_t>(gy);
        const std::size_t x1 = std::min(config_.width - 1, x0 + 1);
        const std::size_t y1 = std::min(config_.height - 1, y0 + 1);
        const float tx = gx - static_cast<float>(x0);
        const float ty = gy - static_cast<float>(y0);
        const float weights[4] = {(1.0F - tx) * (1.0F - ty), tx * (1.0F - ty),
                                  (1.0F - tx) * ty, tx * ty};
        const std::size_t indices[4] = {gridIndex(x0, y0), gridIndex(x1, y0),
                                         gridIndex(x0, y1), gridIndex(x1, y1)};
        for (std::size_t corner = 0; corner < 4; ++corner) {
            GridCell& cell = grid_[indices[corner]];
            cell.velocity += particle.velocity * weights[corner];
            cell.weight += weights[corner];
        }
    }

    for (GridCell& cell : grid_) {
        if (cell.weight > 1e-6F) cell.velocity = cell.velocity / cell.weight;
        cell.preForce = cell.velocity;
        if (cell.weight > 1e-6F) cell.velocity.y += config_.gravity * dt;
    }
    projectVelocity();

    for (LiquidParticle& particle : particles_) {
        const Vec2 picVelocity = sampleGrid(particle.position, false);
        const Vec2 gridDelta = sampleGrid(particle.position, true);
        const Vec2 flipVelocity = particle.velocity + gridDelta;
        particle.velocity = (picVelocity * (1.0F - config_.flipRatio) + flipVelocity * config_.flipRatio).limited(250.0F);
        particle.position += particle.velocity * dt;
        if (particle.position.x < 1.0F || particle.position.x > static_cast<float>(config_.width - 1)) {
            particle.velocity.x *= -0.15F;
            particle.position.x = clampAxis(particle.position.x, config_.width);
        }
        if (particle.position.y < 1.0F || particle.position.y > static_cast<float>(config_.height - 1)) {
            particle.velocity.y *= -0.15F;
            particle.position.y = clampAxis(particle.position.y, config_.height);
        }
        if (!particle.position.isFinite() || !particle.velocity.isFinite()) {
            particle.position = {static_cast<float>(config_.width) * 0.5F,
                                 static_cast<float>(config_.height) * 0.5F};
            particle.velocity = {};
        }
    }
}

Vec2 PicFlipFluid::sampleGrid(Vec2 position, bool delta) const noexcept {
    const float gx = std::clamp(position.x - 0.5F, 0.0F, static_cast<float>(config_.width - 1));
    const float gy = std::clamp(position.y - 0.5F, 0.0F, static_cast<float>(config_.height - 1));
    const std::size_t x0 = static_cast<std::size_t>(gx);
    const std::size_t y0 = static_cast<std::size_t>(gy);
    const std::size_t x1 = std::min(config_.width - 1, x0 + 1);
    const std::size_t y1 = std::min(config_.height - 1, y0 + 1);
    const float tx = gx - static_cast<float>(x0);
    const float ty = gy - static_cast<float>(y0);
    const auto value = [this, delta](std::size_t x, std::size_t y) {
        const GridCell& cell = grid_[y * config_.width + x];
        return delta ? cell.velocity - cell.preForce : cell.velocity;
    };
    const Vec2 top = value(x0, y0) * (1.0F - tx) + value(x1, y0) * tx;
    const Vec2 bottom = value(x0, y1) * (1.0F - tx) + value(x1, y1) * tx;
    return top * (1.0F - ty) + bottom * ty;
}

void PicFlipFluid::projectVelocity() noexcept {
    const auto index = [this](std::size_t x, std::size_t y) { return y * config_.width + x; };
    for (std::size_t y = 1; y + 1 < config_.height; ++y) {
        for (std::size_t x = 1; x + 1 < config_.width; ++x) {
            GridCell& cell = grid_[index(x, y)];
            if (cell.weight <= 1e-6F) continue;
            const float left = grid_[index(x - 1, y)].velocity.x;
            const float right = grid_[index(x + 1, y)].velocity.x;
            const float up = grid_[index(x, y - 1)].velocity.y;
            const float down = grid_[index(x, y + 1)].velocity.y;
            cell.divergence = 0.5F * (right - left + down - up);
        }
    }
    for (int iteration = 0; iteration < 12; ++iteration) {
        for (std::size_t y = 1; y + 1 < config_.height; ++y) {
            for (std::size_t x = 1; x + 1 < config_.width; ++x) {
                GridCell& cell = grid_[index(x, y)];
                cell.nextPressure = (grid_[index(x - 1, y)].pressure + grid_[index(x + 1, y)].pressure +
                                     grid_[index(x, y - 1)].pressure + grid_[index(x, y + 1)].pressure -
                                     cell.divergence) * 0.25F;
            }
        }
        for (GridCell& cell : grid_) cell.pressure = cell.nextPressure;
    }
    for (std::size_t y = 1; y + 1 < config_.height; ++y) {
        for (std::size_t x = 1; x + 1 < config_.width; ++x) {
            GridCell& cell = grid_[index(x, y)];
            const float gradX = 0.5F * (grid_[index(x + 1, y)].pressure - grid_[index(x - 1, y)].pressure);
            const float gradY = 0.5F * (grid_[index(x, y + 1)].pressure - grid_[index(x, y - 1)].pressure);
            cell.velocity = cell.velocity - Vec2{gradX, gradY};
        }
    }
}

std::size_t PicFlipFluid::memoryBytes() const noexcept {
    return grid_.size() * sizeof(GridCell) + particleCapacity_ * sizeof(LiquidParticle);
}

} // namespace cyberfish
