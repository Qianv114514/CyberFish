#pragma once

#include "cyberfish/environment.hpp"
#include "cyberfish/habitat.hpp"

#include <cstdint>
#include <cstddef>

namespace cyberfish {

struct SimulationConfig {
    float width{240.0F};
    float height{240.0F};
    double fixedTimeStep{1.0 / 60.0};
    double maxFrameDelta{0.25};
    std::uint32_t maxStepsPerFrame{16};
    std::uint64_t seed{0xC0FFEEULL};
    std::size_t fishCount{6};
    std::size_t maxFish{12};
    std::size_t maxFood{48};
    std::size_t maxAmbientParticles{100};
    std::size_t flowColumns{32};
    std::size_t flowRows{32};
    double dayLengthSeconds{240.0};
    double initialDayPhase{.25};
    EffectQuality effectCeiling{EffectQuality::High};
    Habitat habitat{Habitat::Classic};
};

} // namespace cyberfish
