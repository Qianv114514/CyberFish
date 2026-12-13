#pragma once

#include "cyberfish/math.hpp"

#include <cstdint>

namespace cyberfish {

enum class DayStage : std::uint8_t { Dawn, Day, Dusk, Night };
enum class EffectQuality : std::uint8_t { Low, Medium, High };

struct VisualEffects {
    bool plantMotion{true};
    bool caustics{true};
    bool bubbles{true};
    bool silt{true};
};

struct EnvironmentLight {
    double phase{};
    DayStage stage{};
    float ambient{};
    float red{};
    float green{};
    float blue{};
    float caustics{};
    Vec2 drift{};
};

class EnvironmentClock {
public:
    explicit EnvironmentClock(double durationSeconds = 240.0, double initialPhase = .25) noexcept;
    void advance(double seconds) noexcept;
    void lockPhase(double phase) noexcept;
    void resume() noexcept { locked_ = false; }
    [[nodiscard]] EnvironmentLight sample() const noexcept;

private:
    double duration_;
    double phase_{};
    bool locked_{};
};

} // namespace cyberfish
