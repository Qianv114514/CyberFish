#include "cyberfish/world.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

namespace cyberfish {
namespace {

SimulationConfig validated(SimulationConfig config) noexcept {
    if (!std::isfinite(config.width) || config.width < 32.0F) config.width = 240.0F;
    if (!std::isfinite(config.height) || config.height < 32.0F) config.height = 240.0F;
    config.maxFish = std::max<std::size_t>(1, config.maxFish);
    config.fishCount = std::min(config.fishCount, config.maxFish);
    config.maxFood = std::max<std::size_t>(1, config.maxFood);
    config.maxAmbientParticles = std::max<std::size_t>(1, config.maxAmbientParticles);
    config.flowColumns = std::max<std::size_t>(2, config.flowColumns);
    config.flowRows = std::max<std::size_t>(2, config.flowRows);
    return config;
}

} // namespace

SimulationWorld::SimulationWorld(SimulationConfig config)
    : config_(validated(config)),
      fish_(config_.maxFish, config_.seed),
      food_(config_.maxFood),
      particles_(config_.maxAmbientParticles, config_.seed ^ 0xBADC0FFEEULL),
      flow_(config_.width, config_.height, config_.flowColumns, config_.flowRows),
      environment_(config_.dayLengthSeconds, config_.initialDayPhase),
      habitatLife_(config_.habitat,bounds()),
      quality_(config_.effectCeiling), ambientRandom_(config_.seed ^ 0x18A96CB9ULL) {
    if (!std::isfinite(config_.fixedTimeStep) || config_.fixedTimeStep <= 0.0) config_.fixedTimeStep = 1.0 / 60.0;
    if (!std::isfinite(config_.maxFrameDelta) || config_.maxFrameDelta < config_.fixedTimeStep) {
        config_.maxFrameDelta = config_.fixedTimeStep;
    }
    if (config_.maxStepsPerFrame == 0) config_.maxStepsPerFrame = 1;
    if (config_.habitat == Habitat::Marine) return;
    fish_.populate(config_.fishCount, bounds());
    const int initialBubbles = quality_ == EffectQuality::Low ? 7 : 24;
    for (int index = 0; index < initialBubbles; ++index) {
        const float x = config_.width * (10.0F + static_cast<float>((index * 37) % 220)) / 240.0F;
        const float y = config_.height * (65.0F + static_cast<float>((index * 53) % 155)) / 240.0F;
        (void)particles_.spawn({x, y}, {0.0F, -4.0F - static_cast<float>(index % 5)},
                               ParticleKind::Bubble, 4.0F + static_cast<float>(index % 4));
    }
}

void SimulationWorld::advance(double elapsedSeconds) noexcept {
    if (!std::isfinite(elapsedSeconds) || elapsedSeconds <= 0.0) return;

    const double accepted = std::min(elapsedSeconds, config_.maxFrameDelta);
    droppedTime_ += elapsedSeconds - accepted;
    accumulator_ += accepted;

    std::uint32_t steps = 0;
    while (accumulator_ + 1e-12 >= config_.fixedTimeStep && steps < config_.maxStepsPerFrame) {
        accumulator_ -= config_.fixedTimeStep;
        ++tickCount_;
        ++steps;
        simulateFixedStep();
    }
    if (accumulator_ >= config_.fixedTimeStep) {
        const double retained = std::fmod(accumulator_, config_.fixedTimeStep);
        droppedTime_ += accumulator_ - retained;
        accumulator_ = retained;
    }
}

bool SimulationWorld::tryFeed(Vec2 surfacePoint) noexcept {
    if (config_.habitat == Habitat::Marine) return false;
    if (!feeder_.tryFeed(food_, surfacePoint)) return false;
    (void)particles_.burst(surfacePoint, 8, ParticleKind::Ripple);
    flow_.addImpulse(surfacePoint, {0.0F, 4.0F + environment_.sample().caustics * 3.0F}, 28.0F);
    return true;
}

void SimulationWorld::disturb(Vec2 position, Vec2 impulse, float radius) noexcept {
    flow_.addImpulse(position, impulse, radius);
    fish_.startle(position, radius, 0.9F);
    habitatLife_.disturb(position,impulse,radius);
    if (config_.habitat == Habitat::Marine)
        (void)particles_.burst(position, 5, ParticleKind::Ripple);
    else
        (void)particles_.burst(position, 18, ParticleKind::Dust);
}

void SimulationWorld::reset() {
    const auto quality = quality_;
    const auto effects = effects_;
    *this = SimulationWorld{config_};
    quality_ = quality;
    effects_ = effects;
}

void SimulationWorld::setQuality(EffectQuality quality) noexcept {
    quality_ = std::min(quality, config_.effectCeiling);
}

void SimulationWorld::setHabitat(Habitat habitat) {
    if (config_.habitat == habitat) return;
    const auto clock = environment_;
    auto config = config_;
    config.habitat = habitat;
    auto replacement = SimulationWorld{config};
    replacement.environment_ = clock;
    replacement.quality_ = quality_;
    replacement.effects_ = effects_;
    *this = std::move(replacement);
}

void SimulationWorld::replenishAmbient() noexcept {
    constexpr std::size_t budgets[]{10, 28, 54};
    constexpr std::uint32_t intervals[]{20, 12, 7};
    const auto tier = static_cast<std::size_t>(quality_);
    const std::size_t capacity = config_.maxAmbientParticles;
    const std::size_t budget = std::min(budgets[tier], capacity - capacity / 4);
    if (particles_.activeCount() >= budget || tickCount_ % intervals[tier] != 0) return;
    const bool bubble = config_.habitat != Habitat::Marine && (tickCount_ / intervals[tier]) % 3 == 0;
    if (bubble ? !effects_.bubbles : !effects_.silt) return;
    const Vec2 position{config_.width * ambientRandom_.range(.09F, .91F),
                        config_.height * (bubble ? .93F : ambientRandom_.range(.18F,.87F))};
    (void)particles_.spawn(position, {ambientRandom_.range(-3.0F,3.0F), bubble ? -8.0F : -.5F},
                           bubble ? ParticleKind::Bubble : ParticleKind::Silt,
                           ambientRandom_.range(3.5F, 8.0F));
}

void SimulationWorld::simulateFixedStep() noexcept {
    environment_.advance(config_.fixedTimeStep);
    flow_.step(config_.fixedTimeStep, environment_.sample().drift);
    fish_.update(config_.fixedTimeStep, bounds(), food_, flow_);
    const auto school = fish_.fish();
    // Stagger the small wakes so a fixed step visits at most one fish.
    constexpr std::uint64_t wakeInterval = 10;
    if (school.size() != 0 && tickCount_ % wakeInterval == 0) {
        const auto& swimming = school[(tickCount_ / wakeInterval) % school.size()];
        flow_.addImpulse(swimming.position, swimming.velocity * -.018F, 20.0F);
    }
    food_.update(config_.fixedTimeStep, bounds(), &flow_);
    habitatLife_.advance(static_cast<float>(config_.fixedTimeStep),bounds(),flow_,food_);
    particles_.update(config_.fixedTimeStep, bounds(), &flow_);
    replenishAmbient();
    feeder_.update(config_.fixedTimeStep);
}

} // namespace cyberfish
