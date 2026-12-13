#pragma once
#include "cyberfish/ecosystem.hpp"

namespace cyberfish::eco {
enum class Input : std::uint8_t {
    Feed, ToggleFood, DoseDown, DoseUp, DoseSmall, DoseMedium, DoseLarge,
    LightDown, LightUp, LightAuto, LightDawn, LightDay, LightDusk, LightNight, LightDefault,
    FlowLeft, FlowRight, FlowUp, FlowDown, FlowStop, FlowDefault,
    WaterChange, PauseToggle, SpeedDown, SpeedUp
};
enum class ControlError : std::uint8_t {
    None, Number, Food, Position, Dose, Light, Flow, WaterChange, Pause, Speed, Kind, Sequence
};
struct ControlResult {
    CommandRecord record{};
    float before{},after{},beforeSecondary{},afterSecondary{};
    ControlError error{ControlError::None};
    bool limited{};
    explicit operator bool() const noexcept { return error==ControlError::None; }
};

[[nodiscard]] InteractionCommand controlInput(Input input,const EcosystemState& state,
                                               Vec2 position={.5F,.12F}) noexcept;
[[nodiscard]] ControlResult dispatch(Ecosystem& world,InteractionCommand command,ResourceLedger* ledger=nullptr) noexcept;
[[nodiscard]] const char* controlMessage(ControlError error) noexcept;
// Software-mapped buttons for the compact preview. No GPIO mapping is implied.
enum class SmallInput : std::uint8_t { FeedPortion, PauseToggle };
[[nodiscard]] ControlResult smallInput(Ecosystem& world,SmallInput action) noexcept;
}
