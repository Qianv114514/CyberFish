#include "cyberfish/tilt_input.hpp"

#include <cmath>

namespace cyberfish {
namespace {

constexpr float gravity = 9.80665F;
constexpr std::uint32_t maximumGapMs = 200;

bool valid(const ImuSample& sample) noexcept {
    for (unsigned i = 0; i < 3; ++i) {
        if (!std::isfinite(sample.accelMps2[i]) || std::abs(sample.accelMps2[i]) > 4.0F * gravity ||
            !std::isfinite(sample.gyroDps[i]) || std::abs(sample.gyroDps[i]) > 500.0F) return false;
    }
    return true;
}

} // namespace

Vec2 TiltInput::planar(const ImuSample& sample) const noexcept {
    auto axis = [&sample](int index) {
        const int absolute = std::abs(index);
        if (absolute < 1 || absolute > 3) return 0.0F;
        return sample.accelMps2[absolute - 1] * (index < 0 ? -1.0F : 1.0F);
    };
    return {axis(axes_.x), axis(axes_.y)};
}

bool TiltInput::calibrate(const ImuSample& sample) noexcept {
    if (calibrated() || !valid(sample) || (hasTimestamp_ && sample.timestampMs == lastMs_)) return false;
    const auto& a = sample.accelMps2;
    const auto& g = sample.gyroDps;
    const float magnitude = std::sqrt(a[0]*a[0] + a[1]*a[1] + a[2]*a[2]);
    if (std::abs(magnitude - gravity) > .35F || g[0]*g[0] + g[1]*g[1] + g[2]*g[2] > 9.0F)
        return false;

    const auto reading = planar(sample);
    if (count_ != 0 && ((reading - zero_).lengthSquared() > .35F * .35F ||
                        sample.timestampMs - lastMs_ > maximumGapMs)) {
        restartCalibration();
    }
    ++count_;
    zero_ += (reading - zero_) / static_cast<float>(count_);
    lastMs_ = sample.timestampMs;
    hasTimestamp_ = true;
    return true;
}

bool TiltInput::update(const ImuSample& sample) noexcept {
    if (!calibrated() || !valid(sample)) return false;
    const std::uint32_t elapsed = hasTimestamp_ ? sample.timestampMs - lastMs_ : 10U;
    if (elapsed == 0) return false;
    if (elapsed > maximumGapMs) {
        noDevice();
        return false;
    }
    lastMs_ = sample.timestampMs;
    hasTimestamp_ = true;
    auto projected = (planar(sample) - zero_) / (gravity * .42F);
    if (projected.lengthSquared() < .035F * .035F) projected = {};
    const float weight = 1.0F - std::exp(-static_cast<float>(elapsed) / 105.0F);
    filtered_ += (projected.limited(1.0F) - filtered_) * weight;
    return true;
}

void TiltInput::restartCalibration() noexcept {
    count_ = 0;
    zero_ = {};
    noDevice();
}

void TiltInput::noDevice() noexcept {
    filtered_ = {};
    hasTimestamp_ = false;
}

} // namespace cyberfish
