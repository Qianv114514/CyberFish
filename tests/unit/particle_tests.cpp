#include "cyberfish/particles.hpp"
#include "cyberfish/flow_field.hpp"
#include "test_harness.hpp"

TEST(particle_pool_stays_bounded_and_reuses_expired_slot) {
    cyberfish::ParticleSystem particles{2, 9U};
    CHECK(particles.spawn({10.0F, 10.0F}, {}, cyberfish::ParticleKind::Dust, 0.1F));
    CHECK(particles.spawn({20.0F, 10.0F}, {}, cyberfish::ParticleKind::Dust, 2.0F));
    CHECK(!particles.spawn({30.0F, 10.0F}, {}, cyberfish::ParticleKind::Dust, 2.0F));
    particles.update(0.1, {0.0F, 0.0F, 100.0F, 100.0F});
    CHECK(particles.activeCount() == 1U);
    CHECK(particles.spawn({30.0F, 10.0F}, {}, cyberfish::ParticleKind::Dust, 2.0F));
}

TEST(particle_burst_is_seeded_and_respects_capacity) {
    cyberfish::ParticleSystem first{10, 42U};
    cyberfish::ParticleSystem second{10, 42U};
    CHECK(first.burst({50.0F, 50.0F}, 8, cyberfish::ParticleKind::Ripple) == 8U);
    CHECK(second.burst({50.0F, 50.0F}, 8, cyberfish::ParticleKind::Ripple) == 8U);
    CHECK(first.particles()[0].velocity.x == second.particles()[0].velocity.x);
    CHECK(first.burst({50.0F, 50.0F}, 8, cyberfish::ParticleKind::Ripple) == 2U);
}

TEST(particles_move_with_flow_field) {
    cyberfish::FlowField flow{100.0F, 100.0F, 8, 8};
    flow.addImpulse({50.0F, 50.0F}, {40.0F, 0.0F}, 50.0F);
    cyberfish::ParticleSystem particles{4, 3U};
    CHECK(particles.spawn({50.0F, 50.0F}, {}, cyberfish::ParticleKind::Dust, 2.0F));
    particles.update(0.1, {0.0F, 0.0F, 100.0F, 100.0F}, &flow);
    CHECK(particles.particles()[0].position.x > 50.0F);
}
