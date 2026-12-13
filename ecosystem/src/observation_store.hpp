#pragma once
#include "cyberfish/ecosystem_observations.hpp"
#include "cyberfish/ecosystem_save.hpp"

namespace cyberfish::eco {
struct ObservationBytes {
    std::array<std::uint8_t,3072> bytes{};
    std::size_t size{};
    [[nodiscard]] ArrayView<const std::uint8_t> view() const noexcept { return {bytes.data(),size}; }
};
[[nodiscard]] SaveError encodeObservations(const SavedWorld& world,const Monitor& monitor,
                                           std::uint8_t page,ObservationBytes& output) noexcept;
[[nodiscard]] SaveError decodeObservations(const SavedWorld& world,const ObservationBytes& input,
                                           Monitor& monitor,std::uint8_t& page) noexcept;
}
