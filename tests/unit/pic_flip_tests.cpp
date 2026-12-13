#include "cyberfish/pic_flip_fluid.hpp"
#include "test_harness.hpp"

#include <cmath>
#include <limits>

TEST(pic_flip_grid_is_bounded_for_documented_resolutions) {
    cyberfish::PicFlipFluid fluid{{32, 48, 150.0F, 0.92F, 1200}};
    CHECK(fluid.gridCellCount() == 32U * 48U);
    CHECK(fluid.particleCapacity() == 1200U);
    CHECK(fluid.memoryBytes() < 2U * 1024U * 1024U);
}

TEST(pic_flip_gravity_moves_particles_downward) {
    cyberfish::PicFlipFluid fluid{{32, 32, 180.0F, 0.92F, 16}};
    CHECK(fluid.addParticle({16.0F, 8.0F}));
    const float before = fluid.particles()[0].position.y;
    fluid.step(1.0 / 60.0);
    CHECK(fluid.particles()[0].position.y > before);
}

TEST(pic_flip_keeps_particle_state_finite_after_repeated_steps) {
    cyberfish::PicFlipFluid fluid{{32, 48, 180.0F, 0.92F, 80}};
    for (int i = 0; i < 60; ++i) CHECK(fluid.addParticle({8.0F + static_cast<float>(i % 8), 8.0F + static_cast<float>(i / 8)}));
    fluid.addImpulse({16.0F, 16.0F}, {50.0F, -20.0F}, 7.0F);
    for (int step = 0; step < 180; ++step) fluid.step(1.0 / 60.0);
    for (const auto& particle : fluid.particles()) {
        CHECK(particle.position.isFinite());
        CHECK(particle.velocity.isFinite());
        CHECK(particle.position.x >= 0.0F && particle.position.x <= 32.0F);
        CHECK(particle.position.y >= 0.0F && particle.position.y <= 48.0F);
    }
}

TEST(pic_flip_invalid_delta_does_not_change_state) {
    cyberfish::PicFlipFluid fluid{{32, 32, 180.0F, 0.92F, 16}};
    CHECK(fluid.addParticle({10.0F, 10.0F}, {2.0F, 3.0F}));
    fluid.step(-1.0);
    fluid.step(std::numeric_limits<double>::infinity());
    CHECK(fluid.particles()[0].position.x == 10.0F);
    CHECK(fluid.particles()[0].position.y == 10.0F);
}
