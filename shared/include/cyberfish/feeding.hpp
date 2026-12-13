#pragma once

#include "cyberfish/food.hpp"

#include <cstddef>

namespace cyberfish {

struct FeedingConfig {
    double cooldown{0.65};
    std::size_t pelletsPerFeed{4};
    float horizontalSpread{20.0F};
    float downwardSpeed{8.0F};
};

class FeedingController {
public:
    explicit FeedingController(FeedingConfig config = {}) noexcept : config_(config) {}

    [[nodiscard]] bool tryFeed(FoodSystem& food, Vec2 surfacePoint) noexcept;
    void update(double deltaSeconds) noexcept;
    [[nodiscard]] double cooldownRemaining() const noexcept { return cooldownRemaining_; }

private:
    FeedingConfig config_;
    double cooldownRemaining_{};
};

} // namespace cyberfish
