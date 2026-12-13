#include "cyberfish/feeding.hpp"

#include <algorithm>
#include <cmath>

namespace cyberfish {

bool FeedingController::tryFeed(FoodSystem& food, Vec2 surfacePoint) noexcept {
    if (cooldownRemaining_ > 0.0 || config_.pelletsPerFeed == 0 || !surfacePoint.isFinite()) return false;

    const float centerIndex = static_cast<float>(config_.pelletsPerFeed - 1U) * 0.5F;
    std::size_t created = 0;
    for (std::size_t index = 0; index < config_.pelletsPerFeed; ++index) {
        const float offset = (static_cast<float>(index) - centerIndex) * config_.horizontalSpread;
        const Vec2 velocity{(static_cast<float>(index) - centerIndex) * 5.0F, config_.downwardSpeed};
        if (food.spawn({surfacePoint.x + offset, surfacePoint.y}, velocity)) ++created;
    }
    if (created == 0) return false;
    cooldownRemaining_ = std::max(0.0, config_.cooldown);
    return true;
}

void FeedingController::update(double deltaSeconds) noexcept {
    if (!std::isfinite(deltaSeconds) || deltaSeconds <= 0.0) return;
    cooldownRemaining_ = std::max(0.0, cooldownRemaining_ - std::min(deltaSeconds, 1.0));
}

} // namespace cyberfish
