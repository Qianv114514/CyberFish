#include "cyberfish/world.hpp"
#include "esp_aquarium.hpp"
#include "test_harness.hpp"

#include <cmath>
#include <vector>

using namespace cyberfish;

TEST(habitat_switch_keeps_the_clock_and_has_exact_species_counts) {
    SimulationConfig config;
    config.fishCount = 9;
    config.habitat = Habitat::Freshwater;
    SimulationWorld world(config);
    CHECK(world.fish().fish().size() == 9);
    CHECK(world.habitatLife().animals().size() == 2);
    CHECK(world.habitatLife().animals()[0].species == HabitatSpecies::BlueDream);
    CHECK(world.habitatLife().animals()[1].species == HabitatSpecies::RiverSnail);
    world.environment().lockPhase(.75);
    CHECK(world.tryFeed({120,8}));
    world.setHabitat(Habitat::Marine);
    CHECK(world.environment().sample().stage == DayStage::Night);
    CHECK(world.fish().fish().size() == 0 && world.food().activeCount() == 0);
    CHECK(!world.tryFeed({120,8}));
    CHECK(world.habitatLife().animals().size() == 3);
    for (const auto& animal : world.habitatLife().animals())
        CHECK(animal.species == HabitatSpecies::MoonJellyfish);
    world.reset();
    CHECK(world.config().habitat == Habitat::Marine && world.habitatLife().animals().size() == 3);
    world.setHabitat(Habitat::Freshwater);
    CHECK(world.fish().fish().size() == 9 && world.tryFeed({120,8}));
}

TEST(habitat_motion_is_fixed_step_bounded_and_reacts_to_local_disturbance) {
    SimulationConfig config;
    config.habitat = Habitat::Freshwater;
    SimulationWorld world(config);
    const auto start = world.habitatLife().animals()[0].position;
    world.disturb(start,{0,-40},25);
    CHECK(world.habitatLife().animals()[0].behavior == HabitatBehavior::TailFlick);
    world.advance(.15);
    CHECK(distance(start,world.habitatLife().animals()[0].position) > 1.0F);
    for (int i=0; i<20; ++i) world.advance(.1);
    CHECK(world.habitatLife().animals()[0].behavior != HabitatBehavior::TailFlick);
    CHECK(world.habitatLife().animals()[1].position.y > 160.0F);
    world.setHabitat(Habitat::Marine);
    world.reset();
    config.habitat = Habitat::Marine;
    SimulationWorld reference(config);
    for (int i=0; i<720; ++i) world.advance(1.0/60.0);
    for (int i=0; i<240; ++i) reference.advance(1.0/20.0);
    for (std::size_t i=0; i<3; ++i) {
        const auto a = world.habitatLife().animals()[i];
        CHECK(a.position.isFinite() && a.position.x > 20 && a.position.x < 220);
        CHECK(a.position.y > 20 && a.position.y < 205);
        CHECK(a.position.x == reference.habitatLife().animals()[i].position.x);
        CHECK(a.animation == reference.habitatLife().animals()[i].animation);
    }
}

TEST(habitat_rgb565_animates_and_matches_every_transfer_band) {
    SimulationWorld classic(esp::displayConfig());
    std::vector<std::uint16_t> reference(esp::pixelCount), full(esp::pixelCount), bands(esp::pixelCount);
    CHECK(esp::render(reference,classic));
    for (auto habitat : {Habitat::Freshwater,Habitat::Marine}) {
        SimulationWorld world(esp::displayConfig(habitat));
        CHECK(esp::render(full,world));
        const auto first = full;
        CHECK(first != reference);
        for (int i=0; i<18; ++i) world.advance(1.0/60.0);
        CHECK(esp::render(full,world));
        CHECK(full != first);
        for (int y=0; y<esp::height; y+=esp::rowsPerTransfer) {
            const int count = esp::width*esp::rowsPerTransfer;
            CHECK(esp::renderRows({bands.data()+y*esp::width,static_cast<std::size_t>(count)},
                                  y,esp::rowsPerTransfer,world));
        }
        CHECK(full == bands);
    }
}

TEST(shrimp_can_consume_a_local_pellet_and_snail_stops_at_the_route_end) {
    SimulationConfig config;
    config.habitat = Habitat::Freshwater;
    config.fishCount = 0;
    SimulationWorld world(config);
    const auto shrimp = world.habitatLife().animals()[0].position;
    CHECK(world.tryFeed({shrimp.x-10,shrimp.y}));
    world.advance(1.0/60.0);
    CHECK(world.habitatLife().animals()[0].behavior == HabitatBehavior::Forage);
    CHECK(world.food().activeCount() == 3);
    for (int i=0; i<58; ++i) world.advance(.1);
    const auto resting = world.habitatLife().animals()[1];
    CHECK(resting.behavior == HabitatBehavior::Rest);
    world.advance(.1);
    CHECK(world.habitatLife().animals()[1].position.x == resting.position.x);
    for (int i=0; i<17; ++i) world.advance(.1);
    CHECK(world.habitatLife().animals()[1].position.x > resting.position.x);
}
