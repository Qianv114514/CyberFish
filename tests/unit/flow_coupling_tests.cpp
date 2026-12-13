#include "cyberfish/food.hpp"
#include "cyberfish/fish_system.hpp"
#include "cyberfish/flow_field.hpp"
#include "test_harness.hpp"

TEST(food_particle_is_carried_by_water_current) {
    cyberfish::FlowField flow{100.0F, 100.0F, 8, 8};
    flow.addImpulse({50.0F, 50.0F}, {80.0F, 0.0F}, 50.0F);
    cyberfish::FoodConfig config{};
    config.gravity = 0.0F;
    config.drag = 0.0F;
    cyberfish::FoodSystem food{2, config};
    CHECK(food.spawn({50.0F, 50.0F}));
    food.update(0.1, {0.0F, 0.0F, 100.0F, 100.0F}, &flow);
    CHECK(food.particle(0).position.x > 50.0F);
}

TEST(fish_velocity_responds_to_water_current) {
    cyberfish::FlowField flow{100.0F, 100.0F, 8, 8};
    flow.addImpulse({50.0F, 50.0F}, {80.0F, 0.0F}, 50.0F);
    cyberfish::FishSystem fish{2, 12U};
    CHECK(fish.spawn({50.0F, 50.0F}, {0.0F, 0.0F}, cyberfish::Species::NeonTetra, 0.1F));
    fish.update(0.1, {0.0F, 0.0F, 100.0F, 100.0F}, flow);
    CHECK(fish.fish()[0].velocity.x > 0.0F);
}
