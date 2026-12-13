#pragma once

#include "cyberfish/boids.hpp"
#include "cyberfish/flow_field.hpp"
#include "cyberfish/random.hpp"

#include <cstddef>
#include <vector>

namespace cyberfish {

class FoodSystem;

class FishSystem {
public:
    explicit FishSystem(std::size_t capacity, std::uint64_t seed) noexcept;

    [[nodiscard]] bool spawn(Vec2 position, Vec2 velocity, Species species = Species::NeonTetra,
                             float hunger = 0.35F) noexcept;
    void populate(std::size_t count, Rect bounds) noexcept;
    void update(double deltaSeconds, Rect bounds, BoidsConfig config = {}) noexcept;
    void update(double deltaSeconds, Rect bounds, FoodSystem& food, BoidsConfig config = {}) noexcept;
    void update(double deltaSeconds, Rect bounds, const FlowField& flow, BoidsConfig config = {}) noexcept;
    void update(double deltaSeconds, Rect bounds, FoodSystem& food, const FlowField& flow,
                BoidsConfig config = {}) noexcept;
    void startle(Vec2 source, float radius, float fleeDuration) noexcept;

    [[nodiscard]] ArrayView<const Fish> fish() const noexcept { return fish_; }
    [[nodiscard]] std::size_t capacity() const noexcept { return fish_.capacity(); }

private:
    void updateInternal(double deltaSeconds, Rect bounds, FoodSystem* food, const FlowField* flow,
                        BoidsConfig config) noexcept;
    std::vector<Fish> fish_;
    std::vector<Fish> next_;
    Random random_;
    std::uint32_t nextId_{1};
};

} // namespace cyberfish
