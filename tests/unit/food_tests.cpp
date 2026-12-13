#include "cyberfish/food.hpp"
#include "test_harness.hpp"

TEST(food_pool_does_not_exceed_capacity_and_reuses_inactive_slot) {
    cyberfish::FoodSystem food{2};
    CHECK(food.spawn({10.0F, 10.0F}));
    CHECK(food.spawn({20.0F, 10.0F}));
    CHECK(!food.spawn({30.0F, 10.0F}));
    CHECK(food.activeCount() == 2U);
    CHECK(food.consume(0U));
    CHECK(food.spawn({30.0F, 10.0F}));
    CHECK(food.activeCount() == 2U);
}

TEST(food_falls_under_gravity_and_drag_reduces_speed) {
    cyberfish::FoodConfig config{};
    config.gravity = 300.0F;
    config.drag = 0.8F;
    cyberfish::FoodSystem food{2, config};
    CHECK(food.spawn({40.0F, 20.0F}, {20.0F, 0.0F}));
    food.update(0.1, {0.0F, 0.0F, 240.0F, 240.0F});
    CHECK(food.particle(0).position.y > 20.0F);
    CHECK(food.particle(0).velocity.x < 20.0F);
}

TEST(food_floor_collision_keeps_particle_inside_bounds) {
    cyberfish::FoodSystem food{1};
    CHECK(food.spawn({50.0F, 99.0F}, {0.0F, 20.0F}));
    food.update(0.1, {0.0F, 0.0F, 100.0F, 100.0F});
    CHECK(food.particle(0).position.y <= 98.0F);
    CHECK(food.particle(0).velocity.y <= 0.0F);
}

TEST(food_expires_after_lifetime) {
    cyberfish::FoodConfig config{};
    config.gravity = 0.0F;
    config.defaultLifetime = 0.1F;
    cyberfish::FoodSystem food{1, config};
    CHECK(food.spawn({20.0F, 20.0F}));
    food.update(0.2, {0.0F, 0.0F, 100.0F, 100.0F});
    CHECK(food.activeCount() == 0U);
}
