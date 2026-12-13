#include "cyberfish/world.hpp"
#include "test_harness.hpp"

TEST(world_feed_command_adds_bounded_food) {
    cyberfish::SimulationWorld world{};
    CHECK(world.tryFeed({120.0F, 22.0F}));
    CHECK(world.food().activeCount() > 0U);
    CHECK(!world.tryFeed({120.0F, 22.0F}));
}

TEST(world_advance_updates_fish_and_food_with_fixed_steps) {
    cyberfish::SimulationConfig config{};
    config.fishCount = 4;
    cyberfish::SimulationWorld world{config};
    CHECK(world.fish().fish().size() == 4U);
    CHECK(world.tryFeed({120.0F, 20.0F}));
    const float before = world.food().particle(0).position.y;
    world.advance(0.1);
    CHECK(world.tickCount() == 6U);
    CHECK(world.food().particle(0).position.y > before);
}

TEST(world_disturbance_triggers_flow_and_flee_behavior) {
    cyberfish::SimulationConfig config{};
    config.fishCount = 2;
    cyberfish::SimulationWorld world{config};
    const auto position = world.fish().fish()[0].position;
    world.disturb(position, {60.0F, 0.0F}, 40.0F);
    CHECK(world.fish().fish()[0].state == cyberfish::FishState::Flee);
    CHECK(world.flow().sample(position).x > 0.0F);
}
