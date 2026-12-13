#include "cyberfish/flow_field.hpp"
#include "test_harness.hpp"

TEST(flow_field_zero_state_samples_finite_velocity) {
    cyberfish::FlowField flow{240.0F, 240.0F, 16, 16};
    const auto velocity = flow.sample({120.0F, 120.0F});
    CHECK(velocity.isFinite());
    CHECK(velocity.lengthSquared() == 0.0F);
}

TEST(flow_field_impulse_moves_water_and_decays) {
    cyberfish::FlowField flow{240.0F, 240.0F, 16, 16};
    flow.addImpulse({120.0F, 120.0F}, {40.0F, 0.0F}, 50.0F);
    const float before = flow.sample({120.0F, 120.0F}).x;
    flow.step(0.1);
    const float after = flow.sample({120.0F, 120.0F}).x;
    CHECK(before > 0.0F);
    CHECK(after < before);
}

TEST(flow_field_tilt_creates_directional_current) {
    cyberfish::FlowField flow{240.0F, 240.0F, 8, 8};
    flow.setTilt({1.0F, 0.0F});
    flow.step(0.1);
    CHECK(flow.sample({120.0F, 120.0F}).x > 0.0F);
}

TEST(flow_field_handles_degenerate_dimensions_without_non_finite_output) {
    cyberfish::FlowField flow{0.0F, -1.0F, 0, 1};
    flow.addImpulse({0.0F, 0.0F}, {100.0F, 100.0F}, 0.0F);
    flow.step(0.1);
    CHECK(flow.sample({0.0F, 0.0F}).isFinite());
}
