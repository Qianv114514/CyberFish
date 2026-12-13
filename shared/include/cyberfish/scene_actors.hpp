#pragma once
#include "cyberfish/array_view.hpp"
#include "cyberfish/fish.hpp"
#include "cyberfish/habitat.hpp"

namespace cyberfish {
struct FoodMark { Vec2 position; bool plankton; };
#ifdef CYBERFISH_PRISM_MOTION
struct SwimPose {
    Vec2 heading{1,0};
    float phase{};
    float turn{};
#ifdef CYBERFISH_LIVING_DEMO
    float growth{1};
#endif
};
#endif
struct SceneActors {
    ArrayView<const Fish> fish;
    ArrayView<const HabitatAnimal> animals;
    ArrayView<const FoodMark> food{nullptr,0};
    float brightness{1};
    float clarity{1};
#ifdef CYBERFISH_PRISM_MOTION
    ArrayView<const SwimPose> swim{nullptr,0};
#endif
};
} // namespace cyberfish
