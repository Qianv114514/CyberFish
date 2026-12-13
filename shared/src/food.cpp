#include "cyberfish/food.hpp"

#include <algorithm>
#include <cmath>

namespace cyberfish {

FoodSystem::FoodSystem(std::size_t capacity, FoodConfig config)
    : particles_(capacity), config_(config) {
    config_.gravity = std::max(0.0F, config_.gravity);
    config_.drag = std::max(0.0F, config_.drag);
    config_.restitution = std::clamp(config_.restitution, 0.0F, 1.0F);
    config_.defaultLifetime = std::max(0.01F, config_.defaultLifetime);
    config_.radius = std::max(0.1F, config_.radius);
}

bool FoodSystem::spawn(Vec2 position, Vec2 velocity, float lifetime) noexcept {
    if (!position.isFinite() || !velocity.isFinite()) return false;
    const auto slot = std::find_if(particles_.begin(), particles_.end(), [](const FoodParticle& p) { return !p.active; });
    if (slot == particles_.end()) return false;
    slot->id = nextId_++;
    slot->position = position;
    slot->velocity = velocity;
    slot->age = 0.0F;
    slot->lifetime = lifetime > 0.0F ? lifetime : config_.defaultLifetime;
    slot->active = true;
    ++activeCount_;
    return true;
}

bool FoodSystem::consume(std::size_t slot) noexcept {
    if (slot >= particles_.size() || !particles_[slot].active) return false;
    particles_[slot].active = false;
    --activeCount_;
    return true;
}

void FoodSystem::update(double deltaSeconds, Rect bounds, const FlowField* flow) noexcept {
    if (!std::isfinite(deltaSeconds) || deltaSeconds <= 0.0) return;
    const float dt = static_cast<float>(std::min(deltaSeconds, 0.1));
    const float dragScale = std::clamp(1.0F - config_.drag * dt, 0.0F, 1.0F);
    const float floorY = bounds.y + std::max(0.0F, bounds.height - config_.radius);
    const float leftX = bounds.x + config_.radius;
    const float rightX = bounds.x + std::max(config_.radius, bounds.width - config_.radius);

    for (FoodParticle& particle : particles_) {
        if (!particle.active) continue;
        particle.age += dt;
        if (particle.age >= particle.lifetime) {
            (void)consume(static_cast<std::size_t>(&particle - particles_.data()));
            continue;
        }
        if (flow != nullptr) particle.velocity += flow->sample(particle.position) * (0.45F * dt);
        particle.velocity.y += config_.gravity * dt;
        particle.velocity = particle.velocity * dragScale;
        particle.position += particle.velocity * dt;
        if (particle.position.x < leftX || particle.position.x > rightX) {
            particle.position.x = std::clamp(particle.position.x, leftX, rightX);
            particle.velocity.x *= -config_.restitution;
        }
        if (particle.position.y > floorY) {
            particle.position.y = floorY;
            particle.velocity.y = -std::abs(particle.velocity.y) * config_.restitution;
        }
        if (!particle.position.isFinite() || !particle.velocity.isFinite()) {
            (void)consume(static_cast<std::size_t>(&particle - particles_.data()));
        }
    }
}

std::optional<std::size_t> FoodSystem::nearest(Vec2 position, float radius) const noexcept {
    if (!position.isFinite() || !std::isfinite(radius) || radius < 0.0F) return std::nullopt;
    const float limitSquared = radius * radius;
    float bestSquared = limitSquared;
    std::optional<std::size_t> best;
    for (std::size_t index = 0; index < particles_.size(); ++index) {
        const FoodParticle& particle = particles_[index];
        if (!particle.active) continue;
        const float squared = (particle.position - position).lengthSquared();
        if (std::isfinite(squared) && squared <= bestSquared) {
            bestSquared = squared;
            best = index;
        }
    }
    return best;
}

} // namespace cyberfish
