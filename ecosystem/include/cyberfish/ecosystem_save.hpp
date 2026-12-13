#pragma once
#include "cyberfish/array_view.hpp"
#include "cyberfish/ecosystem.hpp"

namespace cyberfish::eco {

struct SaveBytes {
    std::array<std::uint8_t,768> bytes{};
    std::size_t size{};
    [[nodiscard]] ArrayView<const std::uint8_t> view() const noexcept { return {bytes.data(),size}; }
};
struct SavedWorld { EcosystemState state{}; std::uint64_t generation{}; };
enum class SaveError { None, Missing, Io, Corrupt, UnsupportedVersion, InvalidState, MissingResource };

[[nodiscard]] SaveError encode(const SavedWorld& record,SaveBytes& bytes) noexcept;
[[nodiscard]] SaveError decode(ArrayView<const std::uint8_t> bytes,SavedWorld& record) noexcept;
[[nodiscard]] const char* describe(SaveError error) noexcept;

// Media operations are scoped to one habitat. The backend owns syncing a written slot.
class SlotMedia {
public:
    virtual ~SlotMedia()=default;
    virtual SaveError read(unsigned slot,SaveBytes& bytes) noexcept=0;
    virtual SaveError write(unsigned slot,ArrayView<const std::uint8_t> bytes) noexcept=0;
};
[[nodiscard]] SaveError readNewest(SlotMedia& media,SavedWorld& record) noexcept;
[[nodiscard]] SaveError writeNext(SlotMedia& media,const EcosystemState& state) noexcept;
} // namespace cyberfish::eco
