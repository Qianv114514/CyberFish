#pragma once

#include "cyberfish/config.hpp"
#include "cyberfish/feeding.hpp"
#include "cyberfish/fish_system.hpp"
#include "cyberfish/food.hpp"
#include "cyberfish/particles.hpp"

#include <cstdint>

namespace cyberfish {

class SimulationWorld {
public:
    explicit SimulationWorld(SimulationConfig config = {});

    void advance(double elapsedSeconds) noexcept;
    [[nodiscard]] bool tryFeed(Vec2 surfacePoint) noexcept;
    void disturb(Vec2 position, Vec2 impulse, float radius) noexcept;
    void setTilt(Vec2 tilt) noexcept { flow_.setTilt(tilt); }
    void reset();
    void setHabitat(Habitat habitat);
    [[nodiscard]] const SimulationConfig& config() const noexcept { return config_; }
    [[nodiscard]] std::uint64_t tickCount() const noexcept { return tickCount_; }
    [[nodiscard]] double droppedTime() const noexcept { return droppedTime_; }
    [[nodiscard]] const FishSystem& fish() const noexcept { return fish_; }
    [[nodiscard]] const FoodSystem& food() const noexcept { return food_; }
    [[nodiscard]] const ParticleSystem& particles() const noexcept { return particles_; }
    [[nodiscard]] const HabitatLife& habitatLife() const noexcept { return habitatLife_; }
    [[nodiscard]] const FlowField& flow() const noexcept { return flow_; }
    [[nodiscard]] EnvironmentClock& environment() noexcept { return environment_; }
    [[nodiscard]] const EnvironmentClock& environment() const noexcept { return environment_; }
    [[nodiscard]] EffectQuality quality() const noexcept { return quality_; }
    void setQuality(EffectQuality quality) noexcept;
    [[nodiscard]] VisualEffects& effects() noexcept { return effects_; }
    [[nodiscard]] const VisualEffects& effects() const noexcept { return effects_; }
    [[nodiscard]] Rect bounds() const noexcept { return {0.0F, 0.0F, config_.width, config_.height}; }

private:
    SimulationConfig config_;
    FishSystem fish_;
    FoodSystem food_;
    ParticleSystem particles_;
    FlowField flow_;
    EnvironmentClock environment_;
    HabitatLife habitatLife_;
    EffectQuality quality_;
    VisualEffects effects_{};
    Random ambientRandom_;
    FeedingController feeder_;
    double accumulator_{};
    double droppedTime_{};
    std::uint64_t tickCount_{};

    void simulateFixedStep() noexcept;
    void replenishAmbient() noexcept;
};

} // namespace cyberfish
