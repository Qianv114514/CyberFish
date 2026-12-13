#include "cyberfish/particles.hpp"

#include <algorithm>
#include <cmath>

namespace cyberfish {

ParticleSystem::ParticleSystem(std::size_t capacity, std::uint64_t seed)
    : particles_(capacity), random_(seed) {}

bool ParticleSystem::spawn(Vec2 position, Vec2 velocity, ParticleKind kind, float lifetime) noexcept {
    if (!position.isFinite() || !velocity.isFinite() || !std::isfinite(lifetime) || lifetime <= 0.0F) return false;
    const auto particle = std::find_if(particles_.begin(), particles_.end(), [](const AmbientParticle& p) { return !p.active; });
    if (particle == particles_.end()) return false;
    particle->position = position;
    particle->velocity = velocity;
    particle->age = 0.0F;
    particle->lifetime = lifetime;
    particle->radius = random_.range(1.0F, kind == ParticleKind::Bubble ? 3.4F : 2.2F);
    particle->kind = kind;
    particle->active = true;
    ++activeCount_;
    return true;
}

std::size_t ParticleSystem::burst(Vec2 position, std::size_t count, ParticleKind kind) noexcept {
    if (!position.isFinite()) return 0;
    std::size_t created = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const float angle = random_.range(0.0F, 6.28318530718F);
        const float speed = random_.range(10.0F, 55.0F);
        const Vec2 velocity{std::cos(angle) * speed, std::sin(angle) * speed};
        if (!spawn(position, velocity, kind, random_.range(0.4F, 1.6F))) break;
        ++created;
    }
    return created;
}

void ParticleSystem::update(double deltaSeconds, Rect bounds, const FlowField* flow) noexcept {
    if (!std::isfinite(deltaSeconds) || deltaSeconds <= 0.0) return;
    const float dt = static_cast<float>(std::min(deltaSeconds, 0.1));
    for (AmbientParticle& particle : particles_) {
        if (!particle.active) continue;
        particle.age += dt;
        if (particle.age >= particle.lifetime) {
            particle.active = false;
            --activeCount_;
            continue;
        }
        if (flow != nullptr) particle.velocity += flow->sample(particle.position) * (0.25F * dt);
        if (particle.kind == ParticleKind::Bubble) particle.velocity.y -= 18.0F * dt;
        if (particle.kind == ParticleKind::Dust) particle.velocity.y += 24.0F * dt;
        if (particle.kind == ParticleKind::Silt) particle.velocity.y += 0.7F * dt;
        particle.velocity = particle.velocity * std::max(0.0F, 1.0F - 0.3F * dt);
        particle.position += particle.velocity * dt;
        if (!particle.position.isFinite() || !particle.velocity.isFinite() ||
            particle.position.y < bounds.y - particle.radius ||
            particle.position.y > bounds.y + bounds.height + particle.radius) {
            particle.active = false;
            --activeCount_;
            continue;
        }
        particle.position.x = std::clamp(particle.position.x, bounds.x, bounds.x + bounds.width);
    }
}

} // namespace cyberfish
