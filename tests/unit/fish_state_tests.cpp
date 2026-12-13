#include "cyberfish/fish_system.hpp"
#include "test_harness.hpp"

TEST(fish_speed_is_limited_after_update) {
    cyberfish::FishSystem school{4, 123U};
    CHECK(school.spawn({50.0F, 50.0F}, {1000.0F, 0.0F}));
    school.update(1.0 / 60.0, {0.0F, 0.0F, 240.0F, 240.0F});
    CHECK(school.fish()[0].velocity.length() <= cyberfish::speciesProfile(cyberfish::Species::NeonTetra).maxSpeed + 0.001F);
}

TEST(fish_startled_by_disturbance_enters_flee_state) {
    cyberfish::FishSystem school{4, 123U};
    CHECK(school.spawn({50.0F, 50.0F}, {10.0F, 0.0F}));
    school.startle({55.0F, 50.0F}, 20.0F, 0.5F);
    CHECK(school.fish()[0].state == cyberfish::FishState::Flee);
}

TEST(fish_flee_state_returns_to_cruise_after_timer) {
    cyberfish::FishSystem school{4, 123U};
    CHECK(school.spawn({50.0F, 50.0F}, {10.0F, 0.0F}));
    school.startle({55.0F, 50.0F}, 20.0F, 0.1F);
    school.update(0.2, {0.0F, 0.0F, 240.0F, 240.0F});
    CHECK(school.fish()[0].state == cyberfish::FishState::Cruise);
}

TEST(fish_school_population_is_deterministic_for_seed) {
    cyberfish::FishSystem first{8, 999U};
    cyberfish::FishSystem second{8, 999U};
    const cyberfish::Rect bounds{0.0F, 0.0F, 240.0F, 240.0F};
    first.populate(6, bounds);
    second.populate(6, bounds);
    CHECK(first.fish().size() == 6U);
    CHECK(first.fish()[0].position.x == second.fish()[0].position.x);
    CHECK(first.fish()[5].position.y == second.fish()[5].position.y);
}
