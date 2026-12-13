#pragma once
#include <cstdint>

namespace cyberfish::esp::prism {
constexpr std::uint16_t rgb565(unsigned r,unsigned g,unsigned b) noexcept {
    return static_cast<std::uint16_t>(((r&248U)<<8U)|((g&252U)<<3U)|(b>>3U));
}
constexpr std::uint16_t water(int row) noexcept {
    const unsigned fall=static_cast<unsigned>(row<196 ? 196-row : 0);
    return rgb565(2U,13U+fall*25U/196U,23U+fall*24U/196U);
}
inline constexpr auto floorAccent=rgb565(13,32,37);
constexpr float fishScale(float depth) noexcept { return .81F+depth*.35F; }
constexpr unsigned fishEdgeAlpha(unsigned alpha, std::uint16_t color) noexcept {
    if (alpha < 3U || alpha > 9U) return alpha;
    // Weight the native RGB565 channels by their contribution to visible luminance.
    const unsigned luminance = 7U * (color >> 11U)
                             + 12U * ((color >> 5U) & 63U)
                             + 2U * (color & 31U);
    return luminance >= 470U ? alpha + 2U : alpha;
}
}
