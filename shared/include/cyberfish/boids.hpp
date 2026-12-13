#pragma once

#include "cyberfish/bounds.hpp"
#include "cyberfish/fish.hpp"

#include "cyberfish/array_view.hpp"

namespace cyberfish {

struct BoidsConfig {
    float separationRadius{-1.0F};
    float alignmentRadius{32.0F};
    float cohesionRadius{32.0F};
    float boundaryMargin{18.0F};
    float separationWeight{1.2F};
    float alignmentWeight{0.72F};
    float cohesionWeight{0.5F};
};

class BoidsSolver {
public:
    [[nodiscard]] static Vec2 steer(ArrayView<const Fish> fish, std::size_t index,
                                    Rect bounds, BoidsConfig config = {}) noexcept;
};

} // namespace cyberfish
