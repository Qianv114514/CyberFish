#include "cyberfish/tilt_input.hpp"
#include "test_harness.hpp"

#include <cmath>
#include <limits>

using namespace cyberfish;

TEST(mock_imu_calibrates_then_maps_screen_axes_and_filters) {
    TiltInput tilt{TiltAxes{2, -1}};
    ImuSample stationary{{.10F, -.15F, 9.8F}, {.2F,.1F,.2F}, 0};
    for (unsigned i = 0; i < TiltInput::calibrationSamples; ++i) {
        stationary.timestampMs += 10;
        CHECK(tilt.calibrate(stationary));
    }
    CHECK(tilt.calibrated());
    ImuSample leaned = stationary;
    leaned.accelMps2[0] += 1.5F;
    leaned.accelMps2[1] += 2.0F;
    leaned.timestampMs += 10;
    CHECK(tilt.update(leaned));
    const auto first = tilt.direction();
    CHECK(first.x > 0.0F && first.y < 0.0F);
    leaned.timestampMs += 100;
    CHECK(tilt.update(leaned));
    CHECK(tilt.direction().x > first.x);
    tilt.noDevice();
    CHECK(tilt.direction().lengthSquared() == 0.0F);
}

TEST(mock_imu_rejects_reverse_time_and_resumes_after_disconnect_or_clock_wrap) {
    TiltInput input;
    ImuSample sample{{0,0,9.80665F}, {0,0,0}, 0};
    for (unsigned i = 0; i < TiltInput::calibrationSamples; ++i) {
        sample.timestampMs = UINT32_MAX - 315 + i * 10;
        CHECK(input.calibrate(sample));
    }
    sample.accelMps2[0] = 1.2F;
    sample.timestampMs = 4;
    CHECK(input.update(sample));
    CHECK(input.direction().x > 0);
    sample.timestampMs = 3;
    CHECK(!input.update(sample));
    CHECK(input.direction().lengthSquared() == 0);
    input.noDevice();
    sample.timestampMs = 14;
    CHECK(input.update(sample));
    CHECK(input.calibrated() && input.direction().x > 0);
    const auto validDirection = input.direction().x;
    sample.accelMps2[0] = std::numeric_limits<float>::infinity();
    sample.timestampMs = 24;
    CHECK(!input.update(sample));
    CHECK(input.direction().x == validDirection);
    sample.accelMps2[0] = 0;
    sample.gyroDps[0] = -501.F;
    CHECK(!input.update(sample));
    sample.gyroDps[0] = 0;
    CHECK(input.update(sample));
}

TEST(mock_imu_rejects_bad_range_motion_and_timestamps) {
    TiltInput tilt;
    ImuSample sample{{0.0F,0.0F,9.81F}, {5.0F,0.0F,0.0F}, 0};
    CHECK(!tilt.calibrate(sample));
    sample.gyroDps[0] = 0.0F;
    CHECK(tilt.calibrate(sample));
    CHECK(!tilt.calibrate(sample));
    for (unsigned i = 1; i < TiltInput::calibrationSamples; ++i) {
        sample.timestampMs += 10;
        CHECK(tilt.calibrate(sample));
    }
    sample.accelMps2[0] = std::numeric_limits<float>::quiet_NaN();
    sample.timestampMs += 10;
    CHECK(!tilt.update(sample));
    sample.accelMps2[0] = 45.0F;
    CHECK(!tilt.update(sample));
    sample.accelMps2[0] = 0.0F;
    sample.gyroDps[1] = 501.F;
    CHECK(!tilt.update(sample));
    sample.gyroDps[1] = 0.0F;
    CHECK(tilt.update(sample));
    CHECK(!tilt.update(sample));
    sample.timestampMs += 350;
    CHECK(!tilt.update(sample));
    CHECK(tilt.direction().lengthSquared() == 0.0F);
}
