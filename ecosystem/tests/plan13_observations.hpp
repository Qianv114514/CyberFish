#pragma once
#include "cyberfish/ecosystem_observations.hpp"
#include <string_view>

namespace plan13 {
using namespace cyberfish::eco;
inline void observations(void (*check)(bool,const char*)) {
    Ecosystem world(HabitatType::Freshwater);
    Monitor monitor;
    auto state=world.snapshot().state();
    monitor.start(state);
    for (unsigned i=0;i<Monitor::manualCapacity+5;++i) {
        const auto c=controlInput(Input::Feed,world.snapshot().state());
        const auto result=dispatch(world,c);
        monitor.command(c,result,0);
    }
    check(monitor.events()==Monitor::manualCapacity && monitor.recent(0).ordinal==Monitor::manualCapacity+5,
          "Plan13 class-specific history is bounded and ordered");
    check(std::string_view(eventTitle(monitor.recent(0)))=="Feed request at capacity",
          "Plan13 full stock is labeled as a request with no addition");
    state.tick=1;
    state.environment.oxygen=.30F;
    monitor.observe(state);
    check(monitor.recent(0).kind==EventKind::OxygenLow,"Plan13 actual low oxygen threshold");
    state.tick=2;
    state.environment.oxygen=.42F;
    monitor.observe(state);
    check(monitor.recent(0).kind==EventKind::OxygenLow,"Plan13 oxygen hysteresis");
    state.tick=3;
    state.environment.oxygen=.51F;
    monitor.observe(state);
    check(monitor.recent(0).kind==EventKind::OxygenRecovered,"Plan13 oxygen recovery threshold");
    ResourceLedger ledger;
    ledger.transfers[0][5]=.01;
    ledger.maintenanceOut[0]=.01;
    state.tick=100;
    monitor.observe(state,&ledger);
    check(monitor.recent(0).kind!=EventKind::Consumption,"Plan13 filtered water removal is not consumption");
    ledger.transfers[0][5]=.03;
    state.tick=200;
    monitor.observe(state,&ledger);
    check(monitor.recent(0).kind==EventKind::Consumption && monitor.recent(0).values[1]>.019F,
          "Plan13 actual feeding ledger becomes an event");
    check(monitor.events()==Monitor::manualCapacity+3,"Plan13 automatic events do not evict user operations");
    state.environment.clarity=.61F;
    state.resources.feed[1].amount=.32F;
    state.organisms[0].behavior=Behavior::Forage;
    for (unsigned i=0;i<110;++i) {
        state.tick+=ticksPerSecond;
        monitor.observe(state);
    }
    const auto readout=readEcology(state);
    check(monitor.trends()==Monitor::trendCapacity && monitor.trend(0).tick==state.tick &&
          monitor.trend(0).reading.clarity==.61F && readout.plankton==.32F &&
          readout.foraging==1 && readout.population==state.size,
          "Plan13 sampled trend and displayed data originate in the same model snapshot");
    Ecosystem compact(HabitatType::Marine,Profile::Embedded);
    check(smallInput(compact,SmallInput::FeedPortion) &&
          compact.snapshot().state().resources.feed[1].amount==.08F &&
          smallInput(compact,SmallInput::PauseToggle) && compact.advance(.1)==0,
          "Plan13 small screen input routes to real model");
}
}
