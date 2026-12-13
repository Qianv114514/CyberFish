#pragma once

#include "cyberfish/math.hpp"

#include <cstddef>
#include <span>
#include <vector>

namespace cyberfish {

struct PicFlipConfig {
    std::size_t width{32};
    std::size_t height{32};
    float gravity{180.0F};
    float flipRatio{0.92F};
    std::size_t maxParticles{1200};
};

struct LiquidParticle {
    Vec2 position{};
    Vec2 velocity{};
};

class PicFlipFluid {
public:
    explicit PicFlipFluid(PicFlipConfig config = {});

    [[nodiscard]] bool addParticle(Vec2 position, Vec2 velocity = {}) noexcept;
    void addImpulse(Vec2 position, Vec2 velocity, float radius) noexcept;
    void step(double deltaSeconds) noexcept;

    [[nodiscard]] std::span<const LiquidParticle> particles() const noexcept { return particles_; }
    [[nodiscard]] std::size_t gridCellCount() const noexcept { return grid_.size(); }
    [[nodiscard]] std::size_t particleCapacity() const noexcept { return particleCapacity_; }
    [[nodiscard]] std::size_t memoryBytes() const noexcept;
    [[nodiscard]] std::size_t width() const noexcept { return config_.width; }
    [[nodiscard]] std::size_t height() const noexcept { return config_.height; }

private:
    struct GridCell {
        Vec2 velocity{};
        Vec2 preForce{};
        float weight{};
        float divergence{};
        float pressure{};
        float nextPressure{};
    };

    [[nodiscard]] Vec2 sampleGrid(Vec2 position, bool delta) const noexcept;
    void projectVelocity() noexcept;

    PicFlipConfig config_;
    std::size_t particleCapacity_;
    std::vector<LiquidParticle> particles_;
    std::vector<GridCell> grid_;
};

} // namespace cyberfish
