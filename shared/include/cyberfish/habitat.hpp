#pragma once

#include "cyberfish/array_view.hpp"
#include "cyberfish/food.hpp"

#include <array>
#include <cstdint>

namespace cyberfish {

enum class Habitat : std::uint8_t { Classic, Freshwater, Marine };
enum class HabitatSpecies : std::uint8_t { BlueDream, RiverSnail, MoonJellyfish };
enum class HabitatBehavior : std::uint8_t { Crawl, Forage, Rest, TailFlick, Drift };

struct HabitatAnimal {
    HabitatSpecies species{};
    HabitatBehavior behavior{};
    Vec2 position{};  // Center of the sprite in the tank.
    float animation{}; // Normalized position within the current sprite loop.
    float width{};     // Sprite width as a fraction of the 240-unit reference tank.
    bool facesRight{};
};

class HabitatLife {
public:
    HabitatLife(Habitat habitat, Rect bounds) noexcept;
    void advance(float dt, Rect bounds, const FlowField& flow, FoodSystem& food) noexcept;
    void disturb(Vec2 center, Vec2 impulse, float radius) noexcept;
    [[nodiscard]] ArrayView<const HabitatAnimal> animals() const noexcept {
        return {animals_.data(), count_};
    }

private:
    void advanceFreshwater(float dt, Rect bounds, FoodSystem& food) noexcept;
    void advanceMarine(float dt, Rect bounds, const FlowField& flow) noexcept;

    Habitat habitat_;
    std::array<HabitatAnimal, 3> animals_{};
    std::array<Vec2, 3> drift_{};
    std::size_t count_{};
    float age_{};
    float dartTime_{};
    float snailRest_{};
    float shrimpHeading_{-1.0F};
    float dartHeading_{1.0F};
    float snailHeading_{-1.0F};
};

} // namespace cyberfish
