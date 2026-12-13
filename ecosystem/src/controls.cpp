#include "cyberfish/ecosystem_controls.hpp"
#include <cmath>

namespace cyberfish::eco {
namespace {
using K=CommandKind;
ControlError invalid(InteractionCommand c) noexcept {
    if (!c.point.isFinite() || !std::isfinite(c.value) || !std::isfinite(c.phase)) return ControlError::Number;
    if (c.food!=FoodType::Pellets && c.food!=FoodType::Plankton) return ControlError::Food;
    switch (c.kind) {
        case K::Feed:
            return c.point.x<0 || c.point.x>1 || c.point.y<0 || c.point.y>1 ? ControlError::Position:ControlError::Dose;
        case K::FeedPreference: return ControlError::Dose;
        case K::Light: return ControlError::Light;
        case K::Flow: return ControlError::Flow;
        case K::WaterChange: return ControlError::WaterChange;
        case K::Pause: return ControlError::Pause;
        case K::Speed: return ControlError::Speed;
    }
    return ControlError::Kind;
}
Vec2 measurement(const EcosystemState& state,InteractionCommand c) noexcept {
    const auto& s=state.settings;
    switch (c.kind) {
        case K::Feed: return {state.resources.feed[static_cast<unsigned>(c.food)].amount,0};
        case K::Light: return {s.lightLevel,s.targetPhase};
        case K::Flow: return s.targetFlow;
        case K::WaterChange: return {s.pendingWaterChange,state.environment.oxygen};
        case K::Pause: return {s.paused ? 1.F:0.F,0};
        case K::Speed: return {s.speed,0};
        case K::FeedPreference: return {s.amount,static_cast<float>(s.food)};
    }
    return {};
}
}

InteractionCommand controlInput(Input input,const EcosystemState& state,Vec2 pos) noexcept {
    const auto& s=state.settings;
    const auto food=s.food;
    switch (input) {
        case Input::Feed: return {K::Feed,food,pos,s.amount};
        case Input::ToggleFood: return {K::FeedPreference,food==FoodType::Pellets ? FoodType::Plankton:FoodType::Pellets,{},s.amount};
        case Input::DoseDown: return {K::FeedPreference,food,{},std::max(.08F,s.amount-.08F)};
        case Input::DoseUp: return {K::FeedPreference,food,{},std::min(1.F,s.amount+.08F)};
        case Input::DoseSmall: return {K::FeedPreference,food,{},.08F};
        case Input::DoseMedium: return {K::FeedPreference,food,{},.24F};
        case Input::DoseLarge: return {K::FeedPreference,food,{},.60F};
        case Input::LightDown: return {K::Light,food,{},std::max(0.F,s.lightLevel-.12F),s.targetPhase};
        case Input::LightUp: return {K::Light,food,{},std::min(1.F,s.lightLevel+.12F),s.targetPhase};
        case Input::LightDefault: return {K::Light,food,{},1.F,-1.F};
        case Input::LightAuto: return {K::Light,food,{},s.lightLevel,-1.F};
        case Input::LightDawn: return {K::Light,food,{},s.lightLevel,0.F};
        case Input::LightDay: return {K::Light,food,{},s.lightLevel,.25F};
        case Input::LightDusk: return {K::Light,food,{},s.lightLevel,.5F};
        case Input::LightNight: return {K::Light,food,{},s.lightLevel,.75F};
        case Input::FlowLeft: return {K::Flow,food,(s.targetFlow+Vec2{-.18F,0}).limited(1)};
        case Input::FlowRight: return {K::Flow,food,(s.targetFlow+Vec2{.18F,0}).limited(1)};
        case Input::FlowUp: return {K::Flow,food,(s.targetFlow+Vec2{0,-.18F}).limited(1)};
        case Input::FlowDown: return {K::Flow,food,(s.targetFlow+Vec2{0,.18F}).limited(1)};
        case Input::FlowStop: return {K::Flow,food,{}};
        case Input::FlowDefault: {
            const auto* habitat=habitatProfile(state.habitat);
            return {K::Flow,food,habitat ? habitat->flow:Vec2{}};
        }
        case Input::WaterChange: return {K::WaterChange,food,{},.35F};
        case Input::PauseToggle: return {K::Pause,food,{},s.paused ? 0.F:1.F};
        case Input::SpeedDown: return {K::Speed,food,{},std::max(.5F,s.speed*.5F)};
        case Input::SpeedUp: return {K::Speed,food,{},std::min(4.F,s.speed*2)};
    }
    return {static_cast<K>(255)};
}

ControlResult dispatch(Ecosystem& world,InteractionCommand command,ResourceLedger* ledger) noexcept {
    ControlResult result;
    if (!validCommand(command)) {
        result.error=invalid(command);
        return result;
    }
    const auto before=measurement(world.snapshot().state(),command);
    if (!world.apply(command,ledger)) {
        result.error=ControlError::Sequence;
        return result;
    }
    const auto state=world.snapshot().state();
    const auto after=measurement(state,command);
    result.record=state.lastCommand;
    result.before=before.x; result.beforeSecondary=before.y;
    result.after=after.x; result.afterSecondary=after.y;
    result.limited=(command.kind==K::Feed || command.kind==K::WaterChange) &&
        after.x-before.x+1e-6F<command.value;
    return result;
}

const char* controlMessage(ControlError error) noexcept {
    switch (error) {
        case ControlError::None: return "Applied";
        case ControlError::Number: return "Values must be finite";
        case ControlError::Food: return "Choose pellets or plankton";
        case ControlError::Position: return "Feed location must be inside the tank";
        case ControlError::Dose: return "Dose is outside the allowed range";
        case ControlError::Light: return "Light and phase must be within 0-1 or Auto";
        case ControlError::Flow: return "Flow vector length must be at most 1";
        case ControlError::WaterChange: return "Water change must be within 0.01-0.85";
        case ControlError::Pause: return "Run state must be paused or running";
        case ControlError::Speed: return "Speed must be within 0.5x-4x";
        case ControlError::Kind: return "Unknown control";
        case ControlError::Sequence: return "Command sequence reached its limit";
    }
    return "Unknown control";
}

ControlResult smallInput(Ecosystem& world,SmallInput input) noexcept {
    const auto state=world.snapshot().state();
    if (input==SmallInput::FeedPortion)
        return dispatch(world,{K::Feed,state.settings.food,{.5F,.12F},.08F});
    if (input==SmallInput::PauseToggle) return dispatch(world,controlInput(Input::PauseToggle,state));
    ControlResult result;
    result.error=ControlError::Kind;
    return result;
}
}
