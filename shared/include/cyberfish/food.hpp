#pragma once

#include "cyberfish/bounds.hpp"
#include "cyberfish/flow_field.hpp"
#include "cyberfish/math.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace cyberfish {

struct FoodConfig {
    float gravity{360.0F};
    float drag{0.65F};
    float restitution{0.18F};
    float defaultLifetime{18.0F};
    float radius{2.0F};
};

struct FoodParticle {
    std::uint32_t id{};
    Vec2 position{};
    Vec2 velocity{};
    float age{};
    float lifetime{};
    bool active{};
};

class FoodSystem {
public:
    explicit FoodSystem(std::size_t capacity, FoodConfig config = {});

    [[nodiscard]] bool spawn(Vec2 position, Vec2 velocity = {}, float lifetime = -1.0F) noexcept;
    [[nodiscard]] bool consume(std::size_t slot) noexcept;
    void update(double deltaSeconds, Rect bounds, const FlowField* flow = nullptr) noexcept;
    [[nodiscard]] std::optional<std::size_t> nearest(Vec2 position, float radius) const noexcept;
    [[nodiscard]] std::size_t activeCount() const noexcept { return activeCount_; }
    [[nodiscard]] std::size_t capacity() const noexcept { return particles_.size(); }
    [[nodiscard]] const FoodParticle& particle(std::size_t slot) const { return particles_.at(slot); }

private:
    std::vector<FoodParticle> particles_;
    FoodConfig config_;
    std::size_t activeCount_{};
    std::uint32_t nextId_{1};
};

} // namespace cyberfish
