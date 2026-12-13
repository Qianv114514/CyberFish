#pragma once

#include "cyberfish/math.hpp"

#include <cstdint>
#include <cstddef>

namespace cyberfish {

enum class Species : std::uint8_t { NeonTetra, Clownfish, Guppy };
enum class FishState : std::uint8_t { Cruise, Wander, SeekFood, ChaseFood, Eat, Flee, Rest };

struct SpeciesProfile {
    const char* name;
    float maxSpeed;
    float maxForce;
    float neighborRadius;
    float separationRadius;
    float separationWeight;
    float alignmentWeight;
    float cohesionWeight;
};

[[nodiscard]] constexpr SpeciesProfile speciesProfile(Species species) noexcept {
    switch (species) {
        case Species::Clownfish: return {"Clownfish", 31.0F, 26.0F, 34.0F, 15.0F, 1.35F, 0.65F, 0.48F};
        case Species::Guppy: return {"Guppy", 42.0F, 33.0F, 29.0F, 12.0F, 1.2F, 0.78F, 0.45F};
        case Species::NeonTetra:
        default: return {"Neon Tetra", 38.0F, 30.0F, 32.0F, 13.0F, 1.2F, 0.72F, 0.5F};
    }
}

struct Fish {
    std::uint32_t id{};
    Species species{Species::NeonTetra};
    FishState state{FishState::Cruise};
    Vec2 position{};
    Vec2 velocity{};
    float hunger{0.35F};
    float stateTimer{};
    float fleeDuration{};
    std::size_t targetFoodSlot{static_cast<std::size_t>(-1)};
};

} // namespace cyberfish
