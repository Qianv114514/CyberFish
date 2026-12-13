#pragma once

#include <cstdint>

namespace cyberfish {

class Random {
public:
    explicit Random(std::uint64_t seed) noexcept : state_(seed == 0 ? 0x9E3779B97F4A7C15ULL : seed) {}

    [[nodiscard]] std::uint32_t nextU32() noexcept {
        state_ ^= state_ >> 12;
        state_ ^= state_ << 25;
        state_ ^= state_ >> 27;
        return static_cast<std::uint32_t>((state_ * 0x2545F4914F6CDD1DULL) >> 32);
    }

    [[nodiscard]] float unit() noexcept {
        return static_cast<float>(nextU32() >> 8) * (1.0F / 16777216.0F);
    }

    [[nodiscard]] float range(float minimum, float maximum) noexcept {
        if (maximum <= minimum) return minimum;
        return minimum + (maximum - minimum) * unit();
    }

private:
    std::uint64_t state_;
};

} // namespace cyberfish
