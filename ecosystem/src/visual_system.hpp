#pragma once
#include "ui_strings_zh.hpp"
#include <array>
#include <cstdint>

namespace cyberfish::eco {
enum class VisualPreset : std::uint8_t { Natural, Cinematic, Artistic, Scientific };
enum class VisualQuality : std::uint8_t { Balanced, High, Performance };
struct VisualTint { std::uint8_t r{},g{},b{},a{}; };
struct VisualStyle { VisualTint tint{}; std::uint8_t horizontalLayers{},edgeBandPixels{}; };

// Display-only settings; deliberately has no reference to simulation state.
class VisualSystem {
public:
    [[nodiscard]] VisualPreset preset() const noexcept { return preset_; }
    [[nodiscard]] VisualQuality quality() const noexcept { return quality_; }
    void setPreset(VisualPreset v) noexcept { if(v<=VisualPreset::Scientific) preset_=v; }
    void setQuality(VisualQuality v) noexcept { if(v<=VisualQuality::Performance) quality_=v; }
    void nextPreset() noexcept { preset_=static_cast<VisualPreset>((static_cast<unsigned>(preset_)+1U)%4U); }
    void nextQuality() noexcept { quality_=static_cast<VisualQuality>((static_cast<unsigned>(quality_)+1U)%3U); }
    [[nodiscard]] VisualStyle style() const noexcept {
        if(quality_==VisualQuality::Performance) return {};
        VisualStyle out{};
        switch(preset_) {
            case VisualPreset::Natural: break; // exact existing art path
            case VisualPreset::Cinematic:
                out.tint={12,50,70,static_cast<std::uint8_t>(quality_==VisualQuality::High?38:26)};
                out.edgeBandPixels=18; break;
            case VisualPreset::Artistic:
                out.tint={78,43,93,static_cast<std::uint8_t>(quality_==VisualQuality::High?64:44)};
                out.edgeBandPixels=28; break;
            case VisualPreset::Scientific:
                out.horizontalLayers=quality_==VisualQuality::High?4:2;
                break;
        }
        return out;
    }
    [[nodiscard]] static const wchar_t* presetName(VisualPreset v) noexcept {
        static constexpr const wchar_t* names[]{ui_zh::presetNatural,ui_zh::presetCinematic,ui_zh::presetArtistic,ui_zh::presetScientific};
        return names[static_cast<unsigned>(v)&3U];
    }
    [[nodiscard]] static const wchar_t* qualityName(VisualQuality v) noexcept {
        static constexpr const wchar_t* names[]{ui_zh::qualityBalanced,ui_zh::qualityHigh,ui_zh::qualityPerformance};
        return names[static_cast<unsigned>(v)%3U];
    }
private:
    VisualPreset preset_{VisualPreset::Natural};
    VisualQuality quality_{VisualQuality::Balanced};
};
} // namespace cyberfish::eco
