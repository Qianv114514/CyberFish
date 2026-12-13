#include "cyberfish/world.hpp"
#include "test_harness.hpp"

#include <limits>

TEST(world_uses_fixed_steps_from_elapsed_time) {
    cyberfish::SimulationWorld world{};
    world.advance(0.1F);
    CHECK(world.tickCount() == 6U);
}

TEST(world_clamps_large_frame_gap_to_bounded_work) {
    cyberfish::SimulationConfig config{};
    config.maxFrameDelta = 0.25F;
    cyberfish::SimulationWorld world{config};
    world.advance(10.0F);
    CHECK(world.tickCount() <= 15U);
    CHECK(world.droppedTime() > 9.0F);
}

TEST(world_ignores_negative_and_non_finite_elapsed_time) {
    cyberfish::SimulationWorld world{};
    world.advance(-1.0F);
    world.advance(std::numeric_limits<float>::infinity());
    CHECK(world.tickCount() == 0U);
}
