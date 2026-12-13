#pragma once

#include "cyberfish/math.hpp"

#include <array>
#include <cstdint>

namespace cyberfish {

struct ImuSample {
    std::array<float, 3> accelMps2{};
    std::array<float, 3> gyroDps{};
    std::uint32_t timestampMs{};
};

// Signed, one-based sensor axes. Screen x increases right and y increases down.
struct TiltAxes {
    std::int8_t x{1};
    std::int8_t y{2};
};

class TiltInput {
public:
    static constexpr unsigned calibrationSamples = 32;
    explicit TiltInput(TiltAxes axes = {}) noexcept : axes_(axes) {}

    // Collect with the prism resting in its neutral position.
    [[nodiscard]] bool calibrate(const ImuSample& sample) noexcept;
    [[nodiscard]] bool update(const ImuSample& sample) noexcept;
    void restartCalibration() noexcept;
    void noDevice() noexcept;
    [[nodiscard]] bool calibrated() const noexcept { return count_ == calibrationSamples; }
    [[nodiscard]] Vec2 direction() const noexcept { return filtered_; }

private:
    [[nodiscard]] Vec2 planar(const ImuSample& sample) const noexcept;
    TiltAxes axes_;
    Vec2 zero_{};
    Vec2 filtered_{};
    unsigned count_{};
    std::uint32_t lastMs_{};
    bool hasTimestamp_{};
};

} // namespace cyberfish
