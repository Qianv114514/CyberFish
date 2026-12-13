#pragma once

#include "cyberfish/bounds.hpp"
#include "cyberfish/flow_field.hpp"
#include "cyberfish/random.hpp"

#include <cstddef>
#include <cstdint>
#include "cyberfish/array_view.hpp"
#include <vector>

namespace cyberfish {

enum class ParticleKind : std::uint8_t { Bubble, Ripple, Dust, Silt };

struct AmbientParticle {
    Vec2 position{};
    Vec2 velocity{};
    float age{};
    float lifetime{};
    float radius{1.0F};
    ParticleKind kind{ParticleKind::Bubble};
    bool active{};
};

class ParticleSystem {
public:
    ParticleSystem(std::size_t capacity, std::uint64_t seed);

    [[nodiscard]] bool spawn(Vec2 position, Vec2 velocity, ParticleKind kind, float lifetime) noexcept;
    [[nodiscard]] std::size_t burst(Vec2 position, std::size_t count, ParticleKind kind) noexcept;
    void update(double deltaSeconds, Rect bounds, const FlowField* flow = nullptr) noexcept;
    [[nodiscard]] std::size_t activeCount() const noexcept { return activeCount_; }
    [[nodiscard]] ArrayView<const AmbientParticle> particles() const noexcept { return particles_; }

private:
    std::vector<AmbientParticle> particles_;
    Random random_;
    std::size_t activeCount_{};
};

} // namespace cyberfish
