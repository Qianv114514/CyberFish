#include "cyberfish/boids.hpp"
#include "test_harness.hpp"

#include <array>

TEST(boids_separation_steers_away_from_close_neighbor) {
    std::array<cyberfish::Fish, 2> fish{};
    fish[0].position = {50.0F, 50.0F};
    fish[0].velocity = {1.0F, 0.0F};
    fish[1].position = {55.0F, 50.0F};
    cyberfish::BoidsConfig config{};
    config.alignmentRadius = 0.0F;
    config.cohesionRadius = 0.0F;
    const auto steering = cyberfish::BoidsSolver::steer(fish, 0, cyberfish::Rect{0, 0, 240, 240}, config);
    CHECK(steering.x < 0.0F);
}

TEST(boids_alignment_turns_toward_neighbor_heading) {
    std::array<cyberfish::Fish, 2> fish{};
    fish[0].position = {50.0F, 50.0F};
    fish[0].velocity = {1.0F, 0.0F};
    fish[1].position = {55.0F, 50.0F};
    fish[1].velocity = {0.0F, 1.0F};
    cyberfish::BoidsConfig config{};
    config.separationRadius = 0.0F;
    config.cohesionRadius = 0.0F;
    const auto steering = cyberfish::BoidsSolver::steer(fish, 0, cyberfish::Rect{0, 0, 240, 240}, config);
    CHECK(steering.y > 0.0F);
}

TEST(boids_cohesion_steers_toward_neighbor_center) {
    std::array<cyberfish::Fish, 2> fish{};
    fish[0].position = {40.0F, 40.0F};
    fish[0].velocity = {0.0F, 1.0F};
    fish[1].position = {60.0F, 40.0F};
    fish[1].velocity = {0.0F, 1.0F};
    cyberfish::BoidsConfig config{};
    config.separationRadius = 0.0F;
    config.alignmentRadius = 0.0F;
    const auto steering = cyberfish::BoidsSolver::steer(fish, 0, cyberfish::Rect{0, 0, 240, 240}, config);
    CHECK(steering.x > 0.0F);
}

TEST(boids_handles_coincident_fish_without_non_finite_values) {
    std::array<cyberfish::Fish, 2> fish{};
    fish[0].id = 1;
    fish[1].id = 2;
    fish[0].position = fish[1].position = {20.0F, 30.0F};
    const auto steering = cyberfish::BoidsSolver::steer(fish, 0, cyberfish::Rect{0, 0, 240, 240});
    CHECK(steering.isFinite());
    CHECK(steering.length() > 0.0F);
}
