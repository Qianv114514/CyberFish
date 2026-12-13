#pragma once
#include "cyberfish/ecosystem.hpp"
#include "cyberfish/array_view.hpp"

namespace cyberfish::eco {
// Preview overlay for an RGB565 buffer beginning at scanline zero.
[[nodiscard]] bool renderSmallStatus(ArrayView<std::uint16_t> band,const EcosystemState& state) noexcept;
}
