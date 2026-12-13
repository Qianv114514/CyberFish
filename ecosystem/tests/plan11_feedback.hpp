#pragma once
#include "cyberfish/ecosystem.hpp"
#include "cyberfish/ecosystem_save.hpp"
#include <array>
#include <cmath>

namespace plan11 {
using namespace cyberfish::eco;
using Pool=ResourcePool;
using Kind=CommandKind;

inline void feedback(void(*check)(bool,const char*)) {
    const auto snapshot=[](const Ecosystem& world){return world.snapshot().state();};
    const auto steps=[](Ecosystem& world,int count,ResourceLedger* ledger=nullptr){
        for (int i=0;i<count;++i) world.advance(.05,ledger);
    };
    for (const auto habitat:{HabitatType::Freshwater,HabitatType::Marine}) {
        Ecosystem world(habitat), other(habitat);
        auto basis=snapshot(world);
        basis.environment.phase=.9999F;
        basis.environment.light=.58F;
        check(world.restore(basis)==StateError::None,"Plan11 phase-wrap fixture");
        steps(world,1);
        auto wrap=snapshot(world);
        check(wrap.environment.phase<.001F && std::abs(wrap.environment.light-basis.environment.light)<.03F,
              "Plan11 automatic day wraps without a light jump");
        check(world.apply({Kind::Light,FoodType::Pellets,{},.24F,.75F}),"Plan11 locked dim command");
        auto before=snapshot(world);
        steps(world,1);
        auto after=snapshot(world);
        check(std::abs(after.environment.light-before.environment.light)<.025F &&
              after.environment.light<before.environment.light,"Plan11 dimming is progressive");
        steps(world,440);
        check(std::abs(snapshot(world).environment.phase-.75F)<.001F,"Plan11 locked phase converges");
        check(world.apply({Kind::Light,FoodType::Pellets,{},.85F,-1.F}),"Plan11 resume phase");
        before=snapshot(world);
        steps(world,1);
        after=snapshot(world);
        check(after.environment.phase>before.environment.phase &&
              after.environment.phase-before.environment.phase<.001F,"Plan11 resumes without phase reset");

        basis=snapshot(other);
        basis.resources.feed[0].amount=.9F;
        basis.resources.feed[0].center={.5F,.5F};
        basis.resources.debris=.45F;
        basis.resources.nutrients=.7F;
        basis.environment.clarity=.38F;
        basis.settings.targetFlow={0,0};
        basis.environment.flow={0,0};
        check(world.restore(basis)==StateError::None && other.restore(basis)==StateError::None,
              "Plan11 current fixture");
        ResourceLedger slow,fast;
        check(world.apply({Kind::Flow,FoodType::Pellets,{.8F,0}},&fast),"Plan11 current command");
        steps(world,1,&fast);
        check(snapshot(world).environment.flow.x>0 && snapshot(world).environment.flow.x<.1F,
              "Plan11 flow eases toward target");
        steps(world,100,&fast);
        steps(other,101,&slow);
        const auto f=snapshot(world), s=snapshot(other);
        check(f.resources.feed[0].center.x>s.resources.feed[0].center.x+.03F &&
              fast.transfers[0][3]<slow.transfers[0][3],"Plan11 current spreads food and reduces settling");
        check(f.environment.oxygen>s.environment.oxygen,"Plan11 surface aeration visible in oxygen");

        ResourceLedger clean,dry;
        check(world.restore(basis)==StateError::None && other.restore(basis)==StateError::None,
              "Plan11 water fixture");
        check(world.apply({Kind::Feed,FoodType::Pellets,{.5F,.28F},.9F},&clean),"Plan11 capped extra feed");
        check(other.apply({Kind::Feed,FoodType::Pellets,{.5F,.28F},.9F},&dry),"Plan11 matched excess control");
        check(clean.rejectedFeed[0]>.79 && snapshot(world).resources.feed[0].amount==1.F,
              "Plan11 saturated feed accounted for");
        check(world.apply({Kind::WaterChange,FoodType::Pellets,{},.62F},&clean),"Plan11 water change");
        steps(world,140,&clean);
        steps(other,140,&dry);
        const auto washed=snapshot(world), matched=snapshot(other);
        check(clean.maintenanceOut[static_cast<unsigned>(Pool::Debris)]>.10 &&
              clean.maintenanceOut[static_cast<unsigned>(Pool::Nutrients)]>.05 &&
              washed.environment.clarity>matched.environment.clarity &&
              washed.resources.nutrients<matched.resources.nutrients,"Plan11 water exchange reduces load");
        for (unsigned i=0;i<resourceCount;++i) {
            const auto pool=static_cast<Pool>(i);
            const double observed=double(amount(washed.resources,pool))-amount(basis.resources,pool);
            check(std::abs(observed-clean.net(pool))<1e-8,"Plan11 resource flow ledger reconciles");
        }
        check(clean.transfers[3][4]>.001 && clean.transfers[4][2]>.001 && clean.transfers[4][1]>.001,
              "Plan11 decomposers and producers transfer mass");

        auto lighting=basis;
        lighting.resources={};
        lighting.resources.biofilm=.2F;
        lighting.resources.nutrients=.5F;
        lighting.environment.clarity=.75F;
        lighting.environment.light=.9F;
        lighting.settings.lightLevel=.9F;
        lighting.settings.targetPhase=.25F;
        check(world.restore(lighting)==StateError::None,"Plan11 bright fixture");
        lighting.environment.light=0;
        lighting.settings.lightLevel=0;
        check(other.restore(lighting)==StateError::None,"Plan11 dark fixture");
        ResourceLedger bright,dark;
        steps(world,200,&bright);
        steps(other,200,&dark);
        check(bright.transfers[4][2]>.01 && dark.transfers[4][2]==0 && dark.transfers[2][3]>0,
              "Plan11 film needs light and decays in darkness");
        lighting.environment.light=.9F;
        lighting.settings.lightLevel=.9F;
        lighting.resources.nutrients=0;
        check(other.restore(lighting)==StateError::None,"Plan11 nutrient-limited fixture");
        ResourceLedger limited;
        steps(other,1,&limited);
        check(limited.transfers[4][2]==0 && limited.transfers[4][1]==0 &&
              limited.habitatNutrientsIn>0,"Plan11 production requires existing nutrients");
    }
}
}
