#pragma once
#include <cmath>

namespace plan12 {
using namespace cyberfish::eco;

inline void decisions(void (*check)(bool,const char*)) {
    Ecosystem world(HabitatType::Freshwater,Profile::Desktop,77);
    auto fixture=world.snapshot().state();
    fixture.environment.oxygen=.35F;
    fixture.organisms[0].behavior=Behavior::Shelter;
    fixture.organisms[0].behaviorSeconds=.5F;
    check(world.restore(fixture)==StateError::None,"Plan12 low-oxygen hysteresis fixture");
    world.advance(.05);
    check(world.snapshot().state().organisms[0].behavior==Behavior::Shelter,
          "Plan12 low-oxygen recovery holds above the entry threshold");
    fixture.environment.oxygen=.67F;
    check(world.restore(fixture)==StateError::None,"Plan12 recovered fixture");
    for (int i=0;i<24;++i) world.advance(.05);
    check(world.snapshot().state().organisms[0].behavior!=Behavior::Shelter,
          "Plan12 sustained higher oxygen releases shelter");

    Ecosystem marine(HabitatType::Marine,Profile::Desktop,77);
    const auto initial=marine.snapshot().state();
    for (int i=0;i<10;++i) marine.advance(.05);
    const auto after=marine.snapshot().state();
    check(initial.rng==after.rng,"Plan12 individual behavior avoids random motion each step");
}

inline void schoolAndFeeding(void (*check)(bool,const char*)) {
    Ecosystem world(HabitatType::Freshwater,Profile::Desktop,77);
    auto fixture=world.snapshot().state();
    fixture.size=2;
    fixture.organisms[0].position=fixture.organisms[1].position={.46F,.45F};
    fixture.organisms[0].velocity=fixture.organisms[1].velocity={};
    check(world.restore(fixture)==StateError::None,"Plan12 cross-species overlap fixture");
    for (int i=0;i<15;++i) world.advance(.05);
    auto result=world.snapshot().state();
    check(distance(result.organisms[0].position,result.organisms[1].position)>.028F,
          "Plan12 cross-species avoidance separates exact overlap");

    fixture.size=1;
    fixture.organisms[0].position={.90F,.42F};
    fixture.organisms[0].velocity={.03F,0};
    check(world.restore(fixture)==StateError::None,"Plan12 boundary fixture");
    bool turnedInside=false;
    for (int i=0;i<50;++i) {
        world.advance(.05);
        result=world.snapshot().state();
        const auto& fish=result.organisms[0];
        turnedInside|=fish.velocity.x<0 && fish.position.x<.919F;
        check(fish.position.x<=.92F,"Plan12 bounded fish");
    }
    check(turnedInside,"Plan12 fish steers away before wall impact");

    fixture.organisms[0].position={.44F,.40F};
    fixture.organisms[0].velocity={};
    fixture.organisms[0].hunger=.8F;
    fixture.organisms[0].energy=.44F;
    fixture.resources.feed[0]={.4F,{.44F,.4F}};
    check(world.restore(fixture)==StateError::None,"Plan12 reachable food fixture");
    ResourceLedger near{};
    for (int i=0;i<20;++i) world.advance(.05,&near);
    const auto ate=world.snapshot().state();
    fixture.resources.feed[0].center={.87F,.17F};
    check(world.restore(fixture)==StateError::None,"Plan12 distant food fixture");
    ResourceLedger far{};
    for (int i=0;i<20;++i) world.advance(.05,&far);
    check(near.transfers[0][5]>.01 && far.transfers[0][5]==0 &&
          ate.organisms[0].energy>world.snapshot().state().organisms[0].energy,
          "Plan12 pellet uptake requires contact and accounts for gained energy");
}

inline void benthicAndMarine(void (*check)(bool,const char*)) {
    Ecosystem marine(HabitatType::Marine,Profile::Embedded,77);
    const auto first=marine.snapshot().state();
    for (int i=0;i<19;++i) marine.advance(.05);
    const auto later=marine.snapshot().state();
    const float differenceA=later.organisms[0].phase-first.organisms[0].phase;
    const float differenceB=later.organisms[1].phase-first.organisms[1].phase;
    const float normalized=differenceA-differenceB;
    check(std::abs(normalized-std::round(normalized))>.015F,
          "Plan12 jelly pulses do not share one fixed rate");
    auto oldSave=first;
    oldSave.organisms[0].position={.896F,.145F};
    oldSave.organisms[0].velocity={.005F,-.006F};
    check(marine.restore(oldSave)==StateError::None,"Plan12 Plan11 jelly edge fixture");
    marine.advance(.05);
    check(distance(marine.snapshot().state().organisms[0].position,oldSave.organisms[0].position)<.003F,
          "Plan12 prior-version positions near a wall keep motion continuity");

    Ecosystem bottom(HabitatType::Freshwater,Profile::Embedded,77);
    bool rested[2]{}, moved[2]{}, foraged[2]{}, flicked=false;
    for (int i=0;i<2400;++i) {
        if (i==1950) check(bottom.apply({CommandKind::Flow,FoodType::Pellets,{1.F,0}}),
                           "Plan12 strong current fixture");
        bottom.advance(.05);
        const auto state=bottom.snapshot().state();
        for (int j=0;j<2;++j) {
            const auto& organism=state.organisms[4+j];
            rested[j]|=organism.behavior==Behavior::Rest;
            moved[j]|=organism.behavior==Behavior::Move;
            foraged[j]|=organism.behavior==Behavior::Forage;
            check(organism.position.y>=.84F && organism.position.y<=.91F,"Plan12 substrate lane");
        }
        flicked|=state.organisms[4].behavior==Behavior::Startled;
        check(state.organisms[5].behavior!=Behavior::Startled,"Plan12 snail does not respond with shrimp tail flick");
    }
    check(rested[0] && rested[1] && moved[0] && moved[1] && foraged[0] && foraged[1] && flicked,
          "Plan12 substrate exploration, pause, graze and shrimp-specific burst");
}
}
