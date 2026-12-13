#pragma once
#include <array>
#include <cstdint>
#include <filesystem>
#include <utility>

namespace cyberfish::eco {
struct UiPreferences {
    std::uint8_t mode{};       // 0 aquarium, 1 workbench
    std::uint8_t visual{};     // 0..3
    std::uint8_t quality{};    // 0 balanced, 1 high, 2 performance
    bool hud{true};
    friend bool operator==(const UiPreferences& a,const UiPreferences& b) noexcept {
        return a.mode==b.mode&&a.visual==b.visual&&a.quality==b.quality&&a.hud==b.hud;
    }
};
inline constexpr std::size_t uiPreferenceRecordSize=14;
using UiPreferenceRecord=std::array<std::uint8_t,uiPreferenceRecordSize>;

[[nodiscard]] std::uint32_t uiPreferenceCrc(const std::uint8_t* bytes,std::size_t size) noexcept;
[[nodiscard]] UiPreferenceRecord encodeUiPreferences(UiPreferences value) noexcept;
[[nodiscard]] bool decodeUiPreferences(const UiPreferenceRecord& bytes,UiPreferences& value) noexcept;
enum class UiPreferenceResult : std::uint8_t { Loaded, Missing, Invalid, IoError };

class UiPreferenceStore {
public:
    explicit UiPreferenceStore(std::filesystem::path path):path_(std::move(path)){}
    [[nodiscard]] UiPreferenceResult load(UiPreferences& value) const noexcept;
    [[nodiscard]] UiPreferenceResult save(UiPreferences value) const noexcept;
    [[nodiscard]] const std::filesystem::path& path() const noexcept { return path_; }
private:
    std::filesystem::path path_;
};
} // namespace cyberfish::eco
