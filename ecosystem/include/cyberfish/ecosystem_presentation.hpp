#pragma once
#include "cyberfish/ecosystem.hpp"
#include "cyberfish/scene_actors.hpp"
#include "cyberfish/world.hpp"

namespace cyberfish::eco {
// Owns presentation-only particles and read-only draw inputs. A render frame
// consumes actors() before any subsequent update.
class Presentation {
public:
    explicit Presentation(HabitatType habitat,Profile profile);
    void update(const WorldSnapshot& snapshot,unsigned ticks,float fraction=1.F,
                const EcosystemState* previous=nullptr) noexcept;
    [[nodiscard]] SceneActors actors() const noexcept {
        return {{fish_.data(),fishCount_},{animals_.data(),animalCount_},{food_.data(),foodCount_},
                brightness_,clarity_
#ifdef CYBERFISH_PRISM_MOTION
                ,{swim_.data(),fishCount_}
#endif
        };
    }
    [[nodiscard]] const SimulationWorld& background() const noexcept { return background_; }
    [[nodiscard]] float time() const noexcept { return time_; }
private:
    SimulationWorld background_;
    std::array<Fish,maxOrganisms> fish_{};
    std::array<HabitatAnimal,maxOrganisms> animals_{};
    std::array<FoodMark,36> food_{};
#ifdef CYBERFISH_PRISM_MOTION
    std::array<SwimPose,maxOrganisms> swim_{};
#endif
    unsigned fishCount_{},animalCount_{},foodCount_{};
    float brightness_{1},clarity_{1},time_{};
};
} // namespace cyberfish::eco
