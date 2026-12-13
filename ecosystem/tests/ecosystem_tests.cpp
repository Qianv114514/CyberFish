#include "cyberfish/ecosystem.hpp"
#include "plan11_feedback.hpp"
#include "plan12_behavior.hpp"
#include "plan13_controls.hpp"
#include "plan13_observations.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>

using namespace cyberfish::eco;

void check(bool ok, const char* what) {
    if (!ok) {
        std::cerr << "FAIL: " << what << '\n';
        std::exit(1);
    }
}

int main() {
    check(!canInhabit(SpeciesId::Clownfish, HabitatType::Freshwater), "freshwater rejects marine fish");
    check(!canInhabit(SpeciesId::RiverSnail, HabitatType::Marine), "marine rejects freshwater snail");
    check(!definition(static_cast<SpeciesId>(255)), "candidate/unknown ID rejected");
    Ecosystem first(HabitatType::Freshwater, Profile::Desktop, 77);
    Ecosystem second(HabitatType::Freshwater, Profile::Desktop, 77);
    auto altered=first.snapshot().state();
    altered.organisms[0].species=SpeciesId::Moon;
    check(first.restore(altered)==StateError::IncompatibleSpecies, "bad restore rejected without mutation");
    for (int i=0;i<400;++i) {
        first.advance(.05);
        second.advance(.025);
        second.advance(.025);
    }
    const auto a=first.snapshot().state(), b=second.snapshot().state();
    check(a.tick==400 && a.tick==b.tick && a.rng==b.rng, "deterministic fixed steps");
    check(a.organisms[0].position.x==b.organisms[0].position.x, "reproducible organism movement");
    check(a.resources.nutrients==b.resources.nutrients, "reproducible resource cycle");
    check(first.advance(NAN)==0 && first.advance(-.1)==0, "invalid elapsed ignored");
    check(first.advance(3600)<=SimulationClock::maxSteps, "catch-up bounded");
    Ecosystem commands(HabitatType::Freshwater), replay(HabitatType::Freshwater);
    const auto initial=commands.snapshot().state();
    const InteractionCommand inputs[]={
        {CommandKind::Feed,FoodType::Pellets,{.37F,.29F},.8F},
        {CommandKind::Light,FoodType::Pellets,{},.35F,.75F},
        {CommandKind::Flow,FoodType::Pellets,{.7F,-.25F}},
        {CommandKind::WaterChange,FoodType::Pellets,{},.5F},
        {CommandKind::Speed,FoodType::Pellets,{},2.F},
        {CommandKind::Pause,FoodType::Pellets,{},1.F}
    };
    for (auto command:inputs) {
        check(commands.apply(command),"valid command");
        const auto record=commands.snapshot().state().lastCommand;
        check(replay.replay(record) && !replay.replay(record),"ordered replay rejects duplicate");
    }
    const auto pending=commands.snapshot().state();
    check(pending.resources.feed[0].amount==.8F && pending.resources.feed[1].amount==0,"typed feed");
    check(initial.environment.light==pending.environment.light && initial.environment.flow.x==pending.environment.flow.x,
          "targets update before the environment eases");
    check(commands.advance(.2)==0 && commands.snapshot().state().tick==0,"paused state");
    check(!commands.apply({CommandKind::Speed,FoodType::Pellets,{},5}),"unsafe speed rejected");
    for (auto* eco:{&commands,&replay}) {
        check(eco->apply({CommandKind::Pause,FoodType::Pellets,{},0.F}),"resume");
        check(eco->advance(.05)==2,"2x speed");
    }
    check(commands.snapshot().state().rng==replay.snapshot().state().rng,"replayed RNG");
    check(commands.snapshot().state().environment.light<initial.environment.light,"fading light");
    check(commands.snapshot().state().environment.flow.x>initial.environment.flow.x,"easing current");

    for (auto habitat:{HabitatType::Freshwater,HabitatType::Marine}) {
        Ecosystem longRun(habitat);
        const auto start=longRun.snapshot().state();
        const auto food=habitat==HabitatType::Marine ? FoodType::Plankton : FoodType::Pellets;
        float maxDebris=0, minClarity=1, minOxygen=1;
        double consumptionEvidence=0;
        for (int i=0;i<360000;++i) {
            if (i%3600==0) check(longRun.apply({CommandKind::Feed,food,{.5F,.65F},.92F}),"long-run feed");
            if (i%8200==0) check(longRun.apply({CommandKind::WaterChange,food,{},.4F}),"long-run maintenance");
            longRun.advance(.05);
            const auto state=longRun.snapshot().state();
            check(validate(state)==StateError::None && state.size==start.size,"long-run bounds");
            maxDebris=std::max(maxDebris,state.resources.debris);
            minClarity=std::min(minClarity,state.environment.clarity);
            minOxygen=std::min(minOxygen,state.environment.oxygen);
            consumptionEvidence=std::max(consumptionEvidence,double(state.organisms[0].energy-start.organisms[0].energy));
        }
        const auto end=longRun.snapshot().state();
        check(end.tick==360000 && maxDebris>.03F,"five-hour resource cycle");
        std::cout << "resource run habitat=" << static_cast<int>(habitat) << " ticks=" << end.tick
                  << " maximum_debris=" << maxDebris << " minimum_clarity=" << minClarity
                  << " minimum_oxygen=" << minOxygen << " peak_energy_gain=" << consumptionEvidence << '\n';
    }
    Ecosystem feeder(HabitatType::Marine);
    auto fed=feeder.snapshot().state();
    fed.organisms[0].hunger=.8F;
    check(feeder.restore(fed)==StateError::None,"feeding fixture");
    check(feeder.apply({CommandKind::Feed,FoodType::Plankton,fed.organisms[0].position,.3F}),"feed plankton");
    for (int i=0;i<20;++i) feeder.advance(.05);
    check(feeder.snapshot().state().organisms[0].hunger<.8F,"filter feeding reduces hunger");
    auto dirty=feeder.snapshot().state();
    dirty.resources.debris=.8F;
    dirty.environment.clarity=.45F;
    check(feeder.restore(dirty)==StateError::None,"maintenance fixture");
    check(feeder.apply({CommandKind::WaterChange,FoodType::Pellets,{},.6F}),"maintenance command");
    for (int i=0;i<100;++i) feeder.advance(.05);
    const auto clean=feeder.snapshot().state();
    check(clean.resources.debris<.6F && clean.environment.clarity>.48F,"gradual cleanup");
    plan11::feedback(check);
    plan12::decisions(check);
    plan12::schoolAndFeeding(check);
    plan12::benthicAndMarine(check);
    plan13::controls(check);
    plan13::observations(check);
    std::cout << "PASS: registry, fixed steps, seeded state, environmental feedback and resource ledger\n";
}
