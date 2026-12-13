#include "cyberfish/fish_system.hpp"
#include "cyberfish/food.hpp"

#include <algorithm>
#include <cmath>

namespace cyberfish {
namespace {

Vec2 desiredSteering(Vec2 direction, Vec2 velocity, float maximumSpeed, float maximumForce) noexcept {
    if (direction.lengthSquared() <= 1e-8F) return {};
    return (direction.normalized() * maximumSpeed - velocity).limited(maximumForce);
}

} // namespace

Vec2 BoidsSolver::steer(ArrayView<const Fish> fish, std::size_t index, Rect bounds, BoidsConfig config) noexcept {
    if (index >= fish.size()) return {};
    const Fish& self = fish[index];
    const SpeciesProfile profile = speciesProfile(self.species);
    const float separationRadius = config.separationRadius >= 0.0F ? config.separationRadius : profile.separationRadius;
    Vec2 separation{};
    Vec2 alignment{};
    Vec2 center{};
    std::size_t separationCount = 0;
    std::size_t alignmentCount = 0;
    std::size_t cohesionCount = 0;

    for (std::size_t otherIndex = 0; otherIndex < fish.size(); ++otherIndex) {
        if (otherIndex == index) continue;
        const Fish& other = fish[otherIndex];
        const Vec2 delta = self.position - other.position;
        const float distanceSquared = delta.lengthSquared();
        if (!std::isfinite(distanceSquared)) continue;
        const float distance = std::sqrt(distanceSquared);

        if (separationRadius > 0.0F && distance < separationRadius) {
            if (distance > 1e-4F) separation += delta / distanceSquared;
            else separation += (self.id < other.id ? Vec2{-1.0F, 0.0F} : Vec2{1.0F, 0.0F});
            ++separationCount;
        }
        if (config.alignmentRadius > 0.0F && distance < config.alignmentRadius && other.velocity.isFinite()) {
            alignment += other.velocity;
            ++alignmentCount;
        }
        if (config.cohesionRadius > 0.0F && distance < config.cohesionRadius) {
            center += other.position;
            ++cohesionCount;
        }
    }

    Vec2 total{};
    if (separationCount != 0) {
        total += desiredSteering(separation / static_cast<float>(separationCount), self.velocity,
                                 profile.maxSpeed, profile.maxForce) * config.separationWeight;
    }
    if (alignmentCount != 0) {
        total += desiredSteering(alignment / static_cast<float>(alignmentCount), self.velocity,
                                 profile.maxSpeed, profile.maxForce) * config.alignmentWeight;
    }
    if (cohesionCount != 0) {
        const Vec2 mean = center / static_cast<float>(cohesionCount);
        total += desiredSteering(mean - self.position, self.velocity, profile.maxSpeed,
                                 profile.maxForce) * config.cohesionWeight;
    }

    const float margin = std::max(0.0F, config.boundaryMargin);
    Vec2 boundary{};
    if (self.position.x < bounds.x + margin) boundary.x += 1.0F;
    if (self.position.x > bounds.x + bounds.width - margin) boundary.x -= 1.0F;
    if (self.position.y < bounds.y + margin) boundary.y += 1.0F;
    if (self.position.y > bounds.y + bounds.height - margin) boundary.y -= 1.0F;
    if (boundary.lengthSquared() > 0.0F) {
        total += desiredSteering(boundary, self.velocity, profile.maxSpeed, profile.maxForce) * 1.5F;
    }
    return total.limited(profile.maxForce * 2.5F);
}

FishSystem::FishSystem(std::size_t capacity, std::uint64_t seed) noexcept
    : random_(seed) {
    fish_.reserve(capacity);
    next_.reserve(capacity);
}

bool FishSystem::spawn(Vec2 position, Vec2 velocity, Species species, float hunger) noexcept {
    if (fish_.size() >= fish_.capacity() || !position.isFinite() || !velocity.isFinite()) return false;
    Fish fish;
    fish.id = nextId_++;
    fish.species = species;
    fish.position = position;
    fish.velocity = velocity.limited(speciesProfile(species).maxSpeed);
    fish.hunger = std::clamp(hunger, 0.0F, 1.0F);
    fish_.push_back(fish);
    next_.push_back(fish);
    return true;
}

void FishSystem::populate(std::size_t count, Rect bounds) noexcept {
    const float innerWidth = std::max(1.0F, bounds.width - 24.0F);
    const float innerHeight = std::max(1.0F, bounds.height - 44.0F);
    constexpr Species species[] = {Species::NeonTetra, Species::Clownfish, Species::Guppy};
    while (count-- > 0 && fish_.size() < fish_.capacity()) {
        const Vec2 position{bounds.x + 12.0F + random_.range(0.0F, innerWidth),
                            bounds.y + 30.0F + random_.range(0.0F, innerHeight)};
        const float angle = random_.range(0.0F, 6.28318530718F);
        const Species type = species[(nextId_ - 1U) % 3U];
        const float speed = random_.range(10.0F, speciesProfile(type).maxSpeed * 0.65F);
        (void)spawn(position, {std::cos(angle) * speed, std::sin(angle) * speed}, type,
                    random_.range(0.2F, 0.8F));
    }
}

void FishSystem::update(double deltaSeconds, Rect bounds, BoidsConfig config) noexcept {
    updateInternal(deltaSeconds, bounds, nullptr, nullptr, config);
}

void FishSystem::update(double deltaSeconds, Rect bounds, FoodSystem& food, BoidsConfig config) noexcept {
    updateInternal(deltaSeconds, bounds, &food, nullptr, config);
}

void FishSystem::update(double deltaSeconds, Rect bounds, const FlowField& flow, BoidsConfig config) noexcept {
    updateInternal(deltaSeconds, bounds, nullptr, &flow, config);
}

void FishSystem::update(double deltaSeconds, Rect bounds, FoodSystem& food, const FlowField& flow,
                        BoidsConfig config) noexcept {
    updateInternal(deltaSeconds, bounds, &food, &flow, config);
}

void FishSystem::updateInternal(double deltaSeconds, Rect bounds, FoodSystem* food, const FlowField* flow,
                                BoidsConfig config) noexcept {
    if (!std::isfinite(deltaSeconds) || deltaSeconds <= 0.0) return;
    const float dt = static_cast<float>(std::min(deltaSeconds, 0.1));
    next_ = fish_;
    for (std::size_t index = 0; index < fish_.size(); ++index) {
        Fish& fish = next_[index];
        const SpeciesProfile profile = speciesProfile(fish.species);
        Vec2 acceleration = BoidsSolver::steer(fish_, index, bounds, config);
        fish.hunger = std::min(1.0F, fish.hunger + dt * 0.01F);

        if (fish.state == FishState::Eat) {
            if (fish.stateTimer + dt >= 0.4F) {
                fish.state = FishState::Cruise;
                fish.stateTimer = 0.0F;
            } else {
                fish.stateTimer += dt;
            }
        } else if (fish.state != FishState::Flee && food != nullptr) {
            const auto target = fish.hunger > 0.35F ? food->nearest(fish.position, 130.0F) : std::nullopt;
            if (target) {
                const Vec2 toFood = food->particle(*target).position - fish.position;
                if (toFood.length() <= 8.0F) {
                    (void)food->consume(*target);
                    fish.hunger = std::max(0.0F, fish.hunger - 0.55F);
                    fish.state = FishState::Eat;
                    fish.stateTimer = 0.0F;
                    fish.targetFoodSlot = static_cast<std::size_t>(-1);
                } else {
                    fish.state = FishState::ChaseFood;
                    fish.targetFoodSlot = *target;
                    acceleration += desiredSteering(toFood, fish.velocity, profile.maxSpeed, profile.maxForce) * 1.8F;
                    fish.stateTimer = 0.0F;
                }
            } else if (fish.state == FishState::ChaseFood || fish.state == FishState::SeekFood) {
                fish.state = FishState::Cruise;
                fish.targetFoodSlot = static_cast<std::size_t>(-1);
            }
        }

        acceleration = acceleration.limited(profile.maxForce * 3.0F);
        fish.velocity = (fish.velocity + acceleration * dt).limited(profile.maxSpeed);
        if (flow != nullptr) fish.velocity += flow->sample(fish.position) * (0.28F * dt);
        fish.velocity = fish.velocity.limited(profile.maxSpeed);
        fish.position += fish.velocity * dt;
        fish.stateTimer += dt;
        if (fish.state == FishState::Flee && fish.stateTimer >= fish.fleeDuration) {
            fish.state = FishState::Cruise;
            fish.stateTimer = 0.0F;
            fish.fleeDuration = 0.0F;
        }
        const float minX = bounds.x + 4.0F;
        const float maxX = bounds.x + std::max(4.0F, bounds.width - 4.0F);
        const float minY = bounds.y + 4.0F;
        const float maxY = bounds.y + std::max(4.0F, bounds.height - 4.0F);
        if (fish.position.x < minX || fish.position.x > maxX) fish.velocity.x *= -0.8F;
        if (fish.position.y < minY || fish.position.y > maxY) fish.velocity.y *= -0.8F;
        fish.position.x = std::clamp(fish.position.x, minX, maxX);
        fish.position.y = std::clamp(fish.position.y, minY, maxY);
    }
    fish_.swap(next_);
}

void FishSystem::startle(Vec2 source, float radius, float fleeDuration) noexcept {
    if (!source.isFinite() || radius <= 0.0F || fleeDuration <= 0.0F) return;
    const float radiusSquared = radius * radius;
    for (Fish& fish : fish_) {
        const Vec2 away = fish.position - source;
        if (away.lengthSquared() > radiusSquared) continue;
        fish.state = FishState::Flee;
        fish.stateTimer = 0.0F;
        fish.fleeDuration = fleeDuration;
        const Vec2 direction = away.lengthSquared() > 1e-8F ? away.normalized() : Vec2{1.0F, 0.0F};
        fish.velocity = direction * speciesProfile(fish.species).maxSpeed;
    }
}

} // namespace cyberfish
