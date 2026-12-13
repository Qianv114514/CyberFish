#include "cyberfish/living_tank.hpp"
#include <iostream>
#include <cstdlib>
using namespace cyberfish::eco;
void check(bool ok,const char* label) {
    if(!ok){std::cerr<<"FAIL: "<<label<<'\n'; std::exit(1);}
}
int main(){
    using C=NutrientCycle;
    C c;
    EcosystemState state{};
    state.environment.oxygen=.8f;
    c.scuds.add({.07f,.84f},c.move(C::Litter,C::Scuds,800));
    const auto litter=c.stock[C::Litter];
    c.forage(c.scuds,C::Scuds,state);
    std::cout<<"intake with no reachable leaf = "<<c.scuds.eaten<<"\n";
    check(!c.scuds.eaten && c.stock[C::Litter]==litter,"no remote feeding");
    check(c.total()==1000000,"mass conserved");

    auto& leaf=c.leaves[0];
    leaf.rest={.80f,.9f}; leaf.mass=35;
    c.forage(c.scuds,C::Scuds,state);
    check(!c.scuds.eaten,"distant fragment");
    leaf.rest=c.scuds.members[0].position;
    leaf.fall=1;
    c.forage(c.scuds,C::Scuds,state);
    check(!c.scuds.eaten,"leaf not settled");
    leaf.fall=0;
    c.forage(c.scuds,C::Scuds,state);
    check(c.scuds.eaten==35 && !leaf.mass && c.stock[C::Litter]==litter-35,"local budget depleted exactly once");
    c.forage(c.scuds,C::Scuds,state);
    check(c.scuds.eaten==35 && c.total()==1000000 && c.scuds.biomass()==c.stock[C::Scuds],"no phantom refill");
    LivingTank t, replay, sea(HabitatType::Marine);
    unsigned contacts=0,falls=0,landings=0;
    for(int i=0;i<4800*4;++i) {
        auto before=t.cycle().leaves;
        const auto prior=t.cycle().scuds;
        t.step(); replay.step(); sea.step();
        const auto& cycle=t.cycle();
        check(cycle.reserved()==replay.cycle().reserved() && cycle.stock==replay.cycle().stock,"repeatable");
        check(!sea.cycle().reserved(),"marine isolation");
        check(cycle.total()==1000000 && cycle.reserved()<=cycle.stock[C::Litter],"all leaves covered by inventory");
        for(unsigned j=0;j<before.size();++j){
            const auto& leaf=cycle.leaves[j];
            if(leaf.fall>before[j].fall) ++falls;
            if(!leaf.fall && before[j].fall) ++landings;
            if(leaf.flash>before[j].flash){
                ++contacts;
                check(leaf.mass<before[j].mass && !leaf.fall,"bite depletes resting fragment");
                bool touching=false;
                for(unsigned k=0;k<cycle.scuds.size;++k)
                    if((cycle.scuds.members[k].position-leaf.rest).lengthSquared()<=C::reach*C::reach)
                        touching=true;
                if(!touching){
                    // A scud may die during the same one-second forage transaction.
                    // Check the pre-frame distance against the speed bound and actual removal.
                    for(unsigned k=0;k<prior.size;++k) {
                        bool removed=true;
                        for(unsigned m=0;m<cycle.scuds.size;++m)
                            if(prior.members[k].id==cycle.scuds.members[m].id) removed=false;
                        if(removed && (prior.members[k].position-leaf.rest).length()<=C::reach+.083f/ticksPerSecond)
                            touching=true;
                    }
                }
                check(touching,"contact on frame of bite");
            }
        }
    }
    std::cout<<"4 days: contacts="<<contacts<<" falls="<<falls<<" landings="<<landings<<" total="<<t.cycle().total()<<'\n';
    check(contacts>200 && falls>50 && landings>50,"repeated feeding");
    LivingTank recovery;
    auto advance=[&](int seconds){ for(int i=0;i<seconds*ticksPerSecond;++i) recovery.step(); };
    advance(6);
    recovery.setLight(false);
    advance(30);
    const auto production=recovery.cycle().produced;
    const auto darkO=recovery.snapshot().state().environment.oxygen;
    const auto beforeMeal=recovery.cycle().scuds.eaten;
    LivingTank dark=recovery;
    recovery.setLight(true);
    advance(24);
    for(unsigned i=0;i<24*ticksPerSecond;++i) dark.step();
    const auto controlO=dark.snapshot().state().environment.oxygen;
    const auto sunO=recovery.snapshot().state().environment.oxygen;
    std::cout<<"oxygen index after darkness="<<darkO<<"; after relighting="<<sunO<<"; continued darkness="<<controlO<<"; new production="<<(recovery.cycle().produced-production)<<"; detritus intake="<<(recovery.cycle().scuds.eaten-beforeMeal)<<'\n';
    check(recovery.cycle().total()==1000000 && recovery.cycle().produced>production &&
        recovery.cycle().scuds.eaten>beforeMeal && recovery.cycle().scuds.size>0 &&
        recovery.snapshot().state().size>0 && sunO>controlO && recovery.cycle().produced>dark.cycle().produced,"short outage and recovery");
    std::cout<<"30 s unlit + 24 s relit: oxygen index "<<darkO<<" -> "<<sunO<<'\n';
    std::cout<<"PASS: local feeding / reserve / fall / replay / marine isolation\n";
}
