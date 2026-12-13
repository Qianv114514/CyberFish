#include "cyberfish/living_tank.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <cstdlib>
using namespace cyberfish::eco;
template<unsigned N>
double visibleFraction(const Colony<N>& group,float gap) {
    unsigned clear=0;
    for(unsigned i=0;i<group.size;++i) {
        bool distinct=true;
        for(unsigned j=0;j<i;++j)
            if((group.members[i].position-group.members[j].position).lengthSquared()<gap*gap) distinct=false;
        clear+=distinct;
    }
    return group.size?double(clear)/group.size:0.;
}
void check(bool v,const char* name) { if(!v) {std::cerr<<"FAIL "<<name<<"\n"; std::exit(1);} }
int main(int argc,char** argv) {
    const int days=argc>1?std::atoi(argv[1]):8;
    for(auto h:{HabitatType::Freshwater,HabitatType::Marine}) {
        for(auto profile:{Profile::Embedded,Profile::Desktop}) {
            LivingTank tank(h,profile);
            auto initial=tank.snapshot().state().size;
            float minO=1,minE=1,maxH=0;
            double fleaVisibility=0,scudVisibility=0;
            for(int sec=0;sec<days*240;++sec) {
                for(int j=0;j<20;++j) tank.step();
                const auto s=tank.snapshot().state();
                check(validate(s)==StateError::None,"valid world");
                check(tank.cycle().total()==1000000,"conserved");
                const auto& life=tank.cycle();
                check(life.fleas.biomass()==life.stock[NutrientCycle::Fleas] &&
                      life.scuds.biomass()==life.stock[NutrientCycle::Scuds],"invertebrate mass");
                if(h==HabitatType::Freshwater) {
                    fleaVisibility+=visibleFraction(life.fleas,4.f/240)/(days*240);
                    scudVisibility+=visibleFraction(life.scuds,10.f/240)/(days*240);
                    if(!life.fleas.size || !life.scuds.size) {
                        std::cerr<<"second="<<sec<<" fleas="<<life.fleas.size<<" scuds="<<life.scuds.size
                                 <<" births="<<life.fleas.born<<"/"<<life.scuds.born<<" prey="<<life.catches<<" ";
                        check(false,"small animals survive");
                    }
                } else check(!life.fleas.size && !life.scuds.size,"marine isolation");
                check(s.size==initial+life.births-life.deaths && s.size<=maxOrganisms,"population ledger");
                check(life.stock[NutrientCycle::Animals]>=(s.size+life.broods)*life.body,"body inventory");
                if(h==HabitatType::Freshwater) {
                    for(auto species:{SpeciesId::Tetra,SpeciesId::Guppy,SpeciesId::BlueDream,SpeciesId::RiverSnail})
                        if(!std::any_of(s.organisms.begin(),s.organisms.begin()+s.size,
                              [&](const auto& animal){return animal.species==species;})) {
                            std::cerr<<"species="<<int(species)<<" second="<<sec<<" births="<<life.births
                                <<" deaths="<<life.deaths<<" minEnergy="<<minE<<" maxHunger="<<maxH<<" stock=";
                            for(auto n:life.stock) std::cerr<<n<<' ';
                            check(false,"species survives");
                        }
                }
                check(s.lastCommand.sequence==0 && s.settings.pendingWaterChange==0 && !s.resources.feed[0].amount,"no intervention");
                minO=std::min(minO,s.environment.oxygen);
                for(int i=0;i<s.size;++i) {
                    minE=std::min(minE,s.organisms[i].energy);
                    maxH=std::max(maxH,s.organisms[i].hunger);
                }
            }
            const auto& c=tank.cycle();
            std::cout<<"habitat="<<int(h)<<" profile="<<int(profile)<<" days="<<days<<" minO="<<minO
                     <<" minEnergy="<<minE<<" maxHunger="<<maxH<<" consumed="<<c.consumed<<" recycled="<<c.recycled
                     <<" total="<<c.total()<<" animals="<<int(tank.snapshot().state().size)
                     <<" births="<<c.births<<" deaths="<<c.deaths
                     <<" fleas="<<c.fleas.size<<" scuds="<<c.scuds.size<<" prey="<<c.catches
                     <<" algae="<<c.fleas.eaten<<" litter="<<c.scuds.eaten
                     <<" preyShare="<<(c.fishIntake?double(c.preyMass)/c.fishIntake:0)
                     <<" spaced="<<fleaVisibility<<"/"<<scudVisibility<<std::endl;
            if(h==HabitatType::Freshwater) check(fleaVisibility>.8 && scudVisibility>.8,"spatial crowding");
            if(h==HabitatType::Freshwater && days>=8)
                check(c.fleas.eaten && c.scuds.eaten && c.catches && c.fleas.born && c.scuds.born,"trophic links");
            check(days<8 || (c.births && c.deaths && c.returned==c.deaths*c.body),"generations");
            check(minO>.32f && minE>.12f && maxH<.87f,"sustained");
            check(c.consumed>0 && c.recycled>0 && c.produced>0,"cycle active");
        }
    }
    LivingTank light, dark, replay;
    dark.setLight(false);
    for(int i=0;i<240*20*4;++i) {
        light.step(); dark.step(); replay.step();
        if(i==1199) check(dark.snapshot().state().environment.oxygen<light.snapshot().state().environment.oxygen,"early dark response");
    }
    check(dark.cycle().produced<light.cycle().produced/10,"requires light");
    check(!dark.snapshot().state().size && !dark.cycle().broods,"long blackout collapses population");
    check(light.cycle().stock==replay.cycle().stock && light.cycle().consumed==replay.cycle().consumed,"determinism");
    dark.setLight(true);
    const auto before=dark.cycle().produced;
    for(int i=0;i<240*20*4;++i) dark.step();
    check(dark.cycle().produced>before && dark.cycle().total()==1000000,"light recovery");
    check(!dark.snapshot().state().size,"no spontaneous restocking");
    std::cout<<"PASS dark control / light recovery / replay\n";
}
