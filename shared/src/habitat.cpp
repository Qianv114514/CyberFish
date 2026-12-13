#include "cyberfish/habitat.hpp"

#include <algorithm>
#include <cmath>

namespace cyberfish {
namespace {

constexpr float tau = 6.283185307F;
constexpr std::array<Vec2,3> jellyCenters{{{189.0F,140.0F},{145.0F,70.0F},{65.0F,133.0F}}};
constexpr std::array<float,3> jellySizes{{.196F,.242F,.326F}};

Vec2 inTank(Rect bounds, Vec2 p) noexcept {
    return {bounds.x + p.x * bounds.width / 240.0F, bounds.y + p.y * bounds.height / 240.0F};
}

float unitPhase(float value) noexcept {
    return value - std::floor(value);
}

float shrimpFloor(float x) noexcept {
    return 215.0F + 4.0F * std::sin(x * .047F);
}

float snailSurface(float x) noexcept {
    return 208.0F - (x - 144.0F) * .40F + 2.2F * std::sin(x * .09F);
}

} // namespace

HabitatLife::HabitatLife(Habitat habitat, Rect bounds) noexcept : habitat_(habitat) {
    if (habitat == Habitat::Freshwater) {
        count_ = 2;
        animals_[0] = {HabitatSpecies::BlueDream, HabitatBehavior::Crawl,
                       inTank(bounds,{110,shrimpFloor(110)}), 0, .196F, false};
        animals_[1] = {HabitatSpecies::RiverSnail, HabitatBehavior::Crawl,
                       inTank(bounds,{155,snailSurface(155)}), 0, .105F, false};
    } else if (habitat == Habitat::Marine) {
        count_ = jellyCenters.size();
        for (std::size_t i = 0; i < count_; ++i) {
            animals_[i] = {HabitatSpecies::MoonJellyfish, HabitatBehavior::Drift,
                           inTank(bounds,jellyCenters[i]), .29F * i, jellySizes[i], false};
        }
    }
}

void HabitatLife::advance(float dt, Rect bounds, const FlowField& flow, FoodSystem& food) noexcept {
    if (count_ == 0) return;
    age_ = std::fmod(age_ + dt, 240.0F);
    if (habitat_ == Habitat::Marine) advanceMarine(dt,bounds,flow);
    else advanceFreshwater(dt,bounds,food);
}

void HabitatLife::advanceFreshwater(float dt, Rect bounds, FoodSystem& food) noexcept {
    auto& shrimp = animals_[0];
    auto& snail = animals_[1];
    const float xRatio = 240.0F / bounds.width;
    float shrimpX = (shrimp.position.x - bounds.x) * xRatio;
    float lift = 0.0F;
    if (dartTime_ > 0.0F) {
        shrimp.behavior = HabitatBehavior::TailFlick;
        shrimpX += dartHeading_ * 50.0F * dt * (dartTime_ / .34F);
        lift = 8.0F * std::sin((1.0F - dartTime_ / .34F) * 3.14159265F);
        dartTime_ = std::max(0.0F,dartTime_ - dt);
        shrimp.animation = .48F + .35F * (1.0F - dartTime_ / .34F);
    } else {
        const auto pellet = food.nearest(shrimp.position,bounds.width * .115F);
        if (pellet) {
            const Vec2 delta = food.particle(*pellet).position - shrimp.position;
            const float pelletX = shrimpX + delta.x * xRatio;
            if (pelletX >= 89 && pelletX <= 133) {
                shrimp.behavior = HabitatBehavior::Forage;
                if (std::abs(delta.x) > bounds.width * .014F)
                    shrimpHeading_ = delta.x > 0 ? 1.0F : -1.0F;
                if (delta.lengthSquared() < bounds.width * bounds.width * .0009F)
                    (void)food.consume(*pellet);
            } else {
                shrimp.behavior = HabitatBehavior::Crawl;
            }
        } else {
            shrimp.behavior = HabitatBehavior::Crawl;
        }
        const float speed = shrimp.behavior == HabitatBehavior::Forage ? 10.0F : 4.7F;
        shrimpX += shrimpHeading_ * speed * dt;
        shrimp.animation = unitPhase(shrimp.animation + dt * (speed > 5.0F ? .92F : .65F));
        if (shrimpX <= 89 || shrimpX >= 133) shrimpHeading_ = shrimpX <= 89 ? 1.0F : -1.0F;
        shrimp.facesRight = shrimpHeading_ > 0.0F;
    }
    shrimpX = std::clamp(shrimpX,89.0F,133.0F);
    shrimp.position = inTank(bounds,{shrimpX,shrimpFloor(shrimpX)-lift});

    float snailX = (snail.position.x - bounds.x) * xRatio;
    if (snailRest_ > 0.0F) {
        snailRest_ = std::max(0.0F,snailRest_ - dt);
        snail.behavior = HabitatBehavior::Rest;
    } else {
        snail.behavior = HabitatBehavior::Crawl;
        snailX += snailHeading_ * 2.45F * dt;
        if (snailX <= 142 || snailX >= 177) {
            snailHeading_ = snailX <= 142 ? 1.0F : -1.0F;
            snailRest_ = 1.5F;
        }
    }
    snailX = std::clamp(snailX,142.0F,177.0F);
    snail.position = inTank(bounds,{snailX,snailSurface(snailX)});
    snail.facesRight = snailHeading_ > 0;
    snail.animation = unitPhase(snail.animation + dt * (snail.behavior == HabitatBehavior::Rest ? .18F : .47F));
}

void HabitatLife::advanceMarine(float dt, Rect bounds, const FlowField& flow) noexcept {
    for (std::size_t i=0; i<count_; ++i) {
        auto& jelly = animals_[i];
        jelly.animation = unitPhase(jelly.animation + dt / 1.5F);
        constexpr std::array<float,3> horizontalPeriods{48.0F,40.0F,30.0F};
        constexpr std::array<float,3> verticalPeriods{60.0F,48.0F,40.0F};
        const float offset = i * 2.1F;
        const Vec2 current = flow.sample(jelly.position).limited(28.0F);
        drift_[i] += ((current * .36F) - drift_[i] * .40F) * dt;
        drift_[i] = drift_[i].limited(24.0F);
        const Vec2 swim{15.0F*std::sin(age_*tau/horizontalPeriods[i]+offset),
                        10.0F*std::sin(age_*tau/verticalPeriods[i]+offset) -
                            1.8F*std::sin(jelly.animation*tau)};
        jelly.position = inTank(bounds,jellyCenters[i] + swim + drift_[i]);
    }
}

void HabitatLife::disturb(Vec2 center, Vec2 impulse, float radius) noexcept {
    if (habitat_ != Habitat::Freshwater || dartTime_ > 0.0F ||
        !center.isFinite() || !impulse.isFinite() || !std::isfinite(radius) ||
        radius <= 0.0F || impulse.lengthSquared() < 36.0F) return;
    auto& shrimp = animals_[0];
    if ((shrimp.position-center).lengthSquared() > radius*radius) return;
    dartHeading_ = -shrimpHeading_;
    dartTime_ = .34F;
    shrimp.behavior = HabitatBehavior::TailFlick;
}

} // namespace cyberfish
