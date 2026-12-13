#include "cyberfish/marine_preview_registry.hpp"
#include "cyberfish/ecosystem_presentation.hpp"
#include "cyberfish/ecosystem_save.hpp"

#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

// Keep failures active in Release builds, with the failing condition in CTest.
#define CHECK(expr) do { if (!(expr)) { \
    std::cerr << __FILE__ << ':' << __LINE__ << " failed: " << #expr << '\n'; \
    std::exit(EXIT_FAILURE); \
} } while (false)

namespace eco = cyberfish::eco;
namespace preview = eco::marine_preview;

void checkRegistry() {
    CHECK(preview::rootId == "marine_m2");
    CHECK(preview::habitats.size() == 4);
    CHECK(preview::species.size() == 8);
    CHECK(preview::findHabitat(preview::rootId) == nullptr);
    CHECK(preview::findHabitat("../marine") == nullptr);
    CHECK(preview::findSpecies("unregistered") == nullptr);

    for (const auto& habitat : preview::habitats) {
        CHECK(preview::findHabitat(habitat.id) == &habitat);
        CHECK(habitat.parentId == preview::rootId);
        CHECK(habitat.stateDirectory == "preview/marine_m2/" + std::string(habitat.id));
        CHECK(!habitat.environmentKey.empty());
    }
    struct Assignment { std::string_view species, habitat; };
    constexpr std::array<Assignment, 8> expected{{
        {"ocellaris_clownfish", "reef_tropical"},
        {"sea_anemone", "reef_tropical"},
        {"chromis_school", "reef_tropical"},
        {"pacific_sardine", "open_pacific"},
        {"manta_ray", "open_pacific"},
        {"hermit_crab", "benthic_indopacific"},
        {"blue_sea_star", "benthic_indopacific"},
        {"moon_jelly", "jellyfish_habitat"}
    }};
    for (const auto& assignment : expected) {
        const auto* entry = preview::findSpecies(assignment.species);
        CHECK(entry != nullptr);
        CHECK(entry->habitatId == assignment.habitat);
        CHECK(preview::findHabitat(entry->habitatId) != nullptr);
        CHECK(!entry->resourcePath.empty());
        CHECK(!entry->behavior.empty());
        CHECK(!entry->animation.empty());
        const auto status = entry->id == "moon_jelly" ? preview::Status::ExistingBaseline
                                                      : preview::Status::PreviewNotIntegrated;
        CHECK(entry->status == status);
    }
}

void checkDefaultMarineWorld() {
    eco::Ecosystem world(eco::HabitatType::Marine, eco::Profile::Desktop);
    eco::Presentation view(eco::HabitatType::Marine, eco::Profile::Desktop);
    const auto initial = world.snapshot();
    view.update(initial, 0);
    CHECK(initial.state().size == 3);
    CHECK(view.actors().fish.size() == 0);
    CHECK(view.actors().animals.size() == 3);
    std::array<cyberfish::HabitatAnimal, 3> firstFrame{};
    for (unsigned i = 0; i < firstFrame.size(); ++i) {
        const auto& organism = initial.state().organisms[i];
        CHECK(organism.species == eco::SpeciesId::Moon);
        firstFrame[i] = view.actors().animals[i];
        CHECK(firstFrame[i].species == cyberfish::HabitatSpecies::MoonJellyfish);
        for (unsigned j = 0; j < i; ++j) {
            CHECK(organism.id != initial.state().organisms[j].id);
            CHECK(firstFrame[i].animation != firstFrame[j].animation);
        }
    }

    for (int tick = 0; tick < 80; ++tick) world.advance(eco::SimulationClock::step);
    const auto updated = world.snapshot();
    view.update(updated, 0);
    CHECK(updated.state().size == 3);
    CHECK(view.actors().fish.size() == 0);
    CHECK(view.actors().animals.size() == 3);
    eco::SaveBytes bytes;
    eco::SavedWorld restored;
    CHECK(eco::encode({updated.state(), 1}, bytes) == eco::SaveError::None);
    CHECK(eco::decode(bytes.view(), restored) == eco::SaveError::None);
    CHECK(restored.state.size == 3);
    for (unsigned i = 0; i < firstFrame.size(); ++i) {
        const auto& before = initial.state().organisms[i];
        const auto& after = updated.state().organisms[i];
        const auto& actor = view.actors().animals[i];
        CHECK(after.id == before.id && after.species == eco::SpeciesId::Moon);
        CHECK(restored.state.organisms[i].id == after.id);
        CHECK(restored.state.organisms[i].species == eco::SpeciesId::Moon);
        CHECK(actor.species == cyberfish::HabitatSpecies::MoonJellyfish);
        CHECK((actor.position - firstFrame[i].position).lengthSquared() > 1e-9F);
        CHECK(std::abs(actor.animation - firstFrame[i].animation) > .0001F);
        CHECK(std::abs(actor.width - firstFrame[i].width) > .000001F);
    }
}

int main() {
    checkRegistry();
    checkDefaultMarineWorld();
    std::cout << "PASS: M2 assignments, candidate isolation, three animated moon jellies and CFCO round trip\n";
}
