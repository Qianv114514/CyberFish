#include "cyberfish/feeding.hpp"
#include "cyberfish/fish_system.hpp"
#include "test_harness.hpp"

TEST(hungry_fish_chases_nearby_food) {
    cyberfish::FishSystem fish{2, 12U};
    cyberfish::FoodSystem food{4};
    CHECK(fish.spawn({40.0F, 50.0F}, {0.0F, 0.0F}, cyberfish::Species::NeonTetra, 0.8F));
    CHECK(food.spawn({90.0F, 50.0F}));
    fish.update(0.1, {0.0F, 0.0F, 240.0F, 240.0F}, food);
    CHECK(fish.fish()[0].state == cyberfish::FishState::ChaseFood);
    CHECK(fish.fish()[0].position.x > 40.0F);
}

TEST(fish_eats_food_on_contact_and_satiety_increases) {
    cyberfish::FishSystem fish{2, 12U};
    cyberfish::FoodSystem food{4};
    CHECK(fish.spawn({40.0F, 50.0F}, {0.0F, 0.0F}, cyberfish::Species::NeonTetra, 0.8F));
    CHECK(food.spawn({41.0F, 50.0F}));
    fish.update(1.0 / 60.0, {0.0F, 0.0F, 240.0F, 240.0F}, food);
    CHECK(fish.fish()[0].state == cyberfish::FishState::Eat);
    CHECK(fish.fish()[0].hunger < 0.8F);
    CHECK(food.activeCount() == 0U);
}

TEST(feed_input_respects_cooldown_and_emits_a_bounded_batch) {
    cyberfish::FoodSystem food{8};
    cyberfish::FeedingController feeder{{0.5, 3, 10.0F, 8.0F}};
    CHECK(feeder.tryFeed(food, {100.0F, 30.0F}));
    CHECK(food.activeCount() == 3U);
    CHECK(!feeder.tryFeed(food, {100.0F, 30.0F}));
    feeder.update(0.5);
    CHECK(feeder.tryFeed(food, {100.0F, 30.0F}));
    CHECK(food.activeCount() == 6U);
}
