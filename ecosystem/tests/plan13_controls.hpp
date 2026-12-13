#pragma once
#include "cyberfish/ecosystem_controls.hpp"

namespace plan13 {
using namespace cyberfish::eco;
inline void controls(void (*check)(bool,const char*)) {
    Ecosystem world(HabitatType::Freshwater), replay(HabitatType::Freshwater);
    const auto command=controlInput(Input::Feed,world.snapshot().state(),{.4F,.25F});
    const auto first=dispatch(world,command);
    check(first && first.before==0 && first.after==.24F && first.record.sequence==1,"Plan13 true feed receipt");
    check(replay.replay(first.record),"Plan13 replay control receipt");
    const auto invalid=dispatch(world,{CommandKind::Flow,FoodType::Pellets,{2,0}});
    check(invalid.error==ControlError::Flow && world.snapshot().state().lastCommand.sequence==1,
          "Plan13 invalid control reports its constraint");
    const auto full=dispatch(world,{CommandKind::Feed,FoodType::Pellets,{.4F,.25F},1.F});
    check(full && full.after==1.F && full.limited && replay.replay(full.record),"Plan13 saturated feed is recorded");
    check(dispatch(world,controlInput(Input::PauseToggle,world.snapshot().state())) &&
          world.advance(.2)==0,"Plan13 control pause");
    check(dispatch(world,controlInput(Input::PauseToggle,world.snapshot().state())) &&
          world.advance(.05)==1,"Plan13 control resume");
    check(dispatch(world,controlInput(Input::LightDay,world.snapshot().state())) &&
          dispatch(world,controlInput(Input::LightAuto,world.snapshot().state())) &&
          world.snapshot().state().settings.targetPhase==-1,"Plan13 phase unlock");
    check(dispatch(world,controlInput(Input::FlowRight,world.snapshot().state())) &&
          dispatch(world,controlInput(Input::FlowDefault,world.snapshot().state())) &&
          world.snapshot().state().settings.targetFlow.x==habitatProfile(HabitatType::Freshwater)->flow.x,
          "Plan13 restore habitat current");
}
}
