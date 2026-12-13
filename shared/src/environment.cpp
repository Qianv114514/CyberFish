#include "cyberfish/environment.hpp"

#include <array>
#include <cmath>

namespace cyberfish {
namespace {

double wrapped(double phase) noexcept {
    const double fraction = phase - std::floor(phase);
    return fraction < 1.0 ? fraction : 0.0;
}

struct Conditions {
    float ambient, red, green, blue, caustics;
    Vec2 drift;
};

constexpr std::array<Conditions, 4> cycle{{
    {.82F, 1.00F, .88F, .74F, .69F, {.038F, -.012F}},
    {1.0F, 1.00F, 1.00F, 1.00F, 1.0F, {}},
    {.76F, 1.00F, .78F, .66F, .63F, {-.05F, .014F}},
    {.57F, .60F, .91F, 1.09F, .26F, {-.017F, -.015F}},
}};

} // namespace

EnvironmentClock::EnvironmentClock(double durationSeconds, double initialPhase) noexcept
    : duration_(std::isfinite(durationSeconds) && durationSeconds >= 1.0 ? durationSeconds : 240.0),
      phase_(std::isfinite(initialPhase) ? wrapped(initialPhase) : .25) {}

void EnvironmentClock::advance(double seconds) noexcept {
    if (!locked_ && std::isfinite(seconds) && seconds > 0.0) {
        phase_ = wrapped(phase_ + std::fmod(seconds, duration_) / duration_);
    }
}

void EnvironmentClock::lockPhase(double phase) noexcept {
    if (!std::isfinite(phase)) return;
    phase_ = wrapped(phase);
    locked_ = true;
}

EnvironmentLight EnvironmentClock::sample() const noexcept {
    const double segment = phase_ * cycle.size();
    const auto index = static_cast<std::size_t>(segment);
    const float u = static_cast<float>(segment - index);
    const float t = u * u * (3.0F - 2.0F * u);
    const auto& left = cycle[index];
    const auto& right = cycle[(index + 1) % cycle.size()];
    const auto blend = [t](float a, float b) { return a + (b - a) * t; };
    return {phase_, static_cast<DayStage>(index), blend(left.ambient, right.ambient),
            blend(left.red, right.red), blend(left.green, right.green), blend(left.blue, right.blue),
            blend(left.caustics, right.caustics), left.drift + (right.drift - left.drift) * t};
}

} // namespace cyberfish
