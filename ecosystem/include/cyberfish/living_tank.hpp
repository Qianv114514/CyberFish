#pragma once
#include "cyberfish/ecosystem.hpp"
#include <algorithm>
#include <cmath>

namespace cyberfish::eco {
template<unsigned Capacity>
struct Colony {
    struct Member {
        Vec2 position,velocity;
        unsigned mass,age,id;
    };
    std::array<Member,Capacity> members{};
    unsigned size{},born{},serial{};
    std::uint64_t eaten{};
    unsigned biomass() const {
        unsigned result=0;
        for(unsigned i=0;i<size;++i) result+=members[i].mass;
        return result;
    }
    void add(Vec2 pos,unsigned mass,unsigned age=0) {
        members[size++]={pos,{},mass,age,++serial};
    }
    void remove(unsigned i) { members[i]=members[--size]; }
    void swim(const EcosystemState& s,bool bottom) {
        for(unsigned i=0;i<size;++i) {
            auto& a=members[i];
            const auto beat=unsigned(s.tick+a.id*37);
            if(beat%(bottom?24:9)==0) {
                // Use a different stroke and preferred depth per individual.
                const unsigned hash=(beat*2654435761u)^(a.id*2246822519u);
                const float angle=float((hash^(hash>>16))%628)*.01f;
                const float lane=float((a.id*73)%101)*.01f-.5f;
                // Scuds crawl over litter. Fleas dart up, sink and migrate with light.
                const float y=bottom ? .875f+.115f*lane : .32f+.25f*s.environment.light+.32f*lane;
                const float bank=(a.id%2?.115f:.885f)+lane*.055f;
                const float freeWater=.13f+.74f*float((a.id*43)%97)/96.f;
                const float home=(!bottom && a.id%3==0)?bank:freeWater;
                a.velocity.x=(bottom?.022f:.039f)*std::cos(angle)+(home-a.position.x)*(bottom?.055f:.094f);
                a.velocity.y=(y-a.position.y)*.13f+(bottom?.012f:.061f)*std::sin(angle);
                const float gap=bottom?.058f:.024f;
                for(unsigned j=0;j<size;++j) {
                    if(i==j) continue;
                    const auto delta=a.position-members[j].position;
                    if(delta.lengthSquared()<gap*gap)
                        a.velocity+=delta*(bottom?.54f:1.3f);
                }
                a.velocity=a.velocity.limited(bottom?.048f:.107f);
                if(!bottom) a.velocity.y-=.036f;
            }
            if(!bottom) a.velocity.y+=.008f;
            a.position+=a.velocity*(1.f/ticksPerSecond);
            auto bounce=[](float& p,float& v,float lo,float hi) {
                if(p<lo || p>hi) { p=std::clamp(p,lo,hi); v=-v; }
            };
            bounce(a.position.x,a.velocity.x,.04f,.96f);
            bounce(a.position.y,a.velocity.y,bottom?.79f:.10f,bottom?.955f:.77f);
        }
    }
};
// One conserved nutrient tracer, in millionths of the initial inventory.
// Hunger, energy and oxygen are dimensionless indicators, not additional mass.
struct NutrientCycle {
    enum Pool { Mineral, Plants, Plankton, Film, Animals, Litter, Fleas, Scuds, Count };
    Colony<32> fleas;
    Colony<7> scuds;
    std::uint64_t catches{},preyMass{},fishIntake{};
    std::array<unsigned,Count> stock{260000,160000,180000,130000,130000,140000};
    std::uint64_t produced{},consumed{},recycled{};
    // Structural mass is reserved inside Animals. Only the surplus is metabolised.
    static constexpr unsigned body=2400;
    std::uint64_t births{},deaths{},returned{};
    unsigned broods{};
    unsigned total() const {
        unsigned n=0;
        for(auto value:stock) n+=value;
        return n;
    }
    float fraction(Pool p) const { return stock[p]*.000001f; }
    unsigned move(Pool from,Pool to,float requested) {
        auto n=std::min(stock[from],unsigned(std::max(0.f,requested)+.5f));
        stock[from]-=n;
        stock[to]+=n;
        return n;
    }
    // Fragments are spatial tags on existing litter, never a ninth nutrient pool.
    struct Leaf {
        Vec2 rest{};
        unsigned mass{},fall{},duration{},serial{},owner{},flash{},age{};
        Vec2 position() const {
            if(!fall) return rest;
            const float u=float(fall)/duration;
            return {rest.x+.031f*u*std::sin(9.f*u+serial),rest.y-.25f*u};
        }
    };
    static constexpr float reach=8.f/240.f;
    static constexpr unsigned leafSize=680;
    std::array<Leaf,7> leaves{};
    unsigned reserved() const {
        unsigned n=0;
        for(const auto& leaf:leaves) n+=leaf.mass;
        return n;
    }
    void settle() {
        auto mobile=stock[Litter]-reserved();
        for(unsigned j=0;j<leaves.size();++j) {
            auto& leaf=leaves[j];
            if(leaf.flash) --leaf.flash;
            if(leaf.fall) --leaf.fall;
            if(leaf.mass && ++leaf.age>ticksPerSecond*22) {
                // Untouched leaves break down into mobile detritus in the same pool.
                mobile+=leaf.mass;
                leaf.mass=0;
            }
            if(leaf.mass || leaf.flash || mobile<leafSize) continue;
            const auto h=(++leaf.serial*2654435761u)^(j*2246822519u);
            leaf.rest={.11f+.13f*j+.0007f*(int(h%101)-50), .845f+.001f*((h>>9)%87)};
            leaf.age=0;
            leaf.mass=leafSize;
            mobile-=leaf.mass;
            // Stagger the initial leaf bed; replacements drift down over 1.2–1.8 s.
            leaf.duration=24+(h>>24)%13;
            leaf.fall=leaf.serial==1 ? (j%2?leaf.duration:0) : leaf.duration;
        }
    }
    void crawl() {
        // Retain feeding territories across births and deaths, not array indices.
        for(auto& leaf:leaves) {
            if(!leaf.owner) continue;
            bool live=false;
            for(unsigned i=0;i<scuds.size;++i) live|=scuds.members[i].id==leaf.owner;
            if(!live) leaf.owner=0;
        }
        for(unsigned i=0;i<scuds.size;++i) {
            auto& a=scuds.members[i];
            Leaf* best=nullptr;
            float d=10.f;
            for(auto& leaf:leaves) {
                if(leaf.owner==a.id) { best=&leaf; break; }
                if(leaf.owner || !leaf.mass) continue;
                const float gap=(leaf.rest-a.position).lengthSquared();
                if(gap<d) { best=&leaf; d=gap; }
            }
            if(!best) continue;
            best->owner=a.id;
            if(!best->mass || best->fall>8) continue;
            // Approach the side, not the leaf centre, so the mouth touches the rim.
            auto target=best->rest;
            target.x+=a.position.x<target.x?-.019f:.019f;
            target.y-=.010f+.004f*std::sin(.31f*best->age+a.id);
            const auto delta=target-a.position;
            a.velocity=(delta*3.6f).limited(.083f);
            a.position+=a.velocity*(1.f/ticksPerSecond);
        }
    }
    unsigned shred(Vec2 pos,float desired) {
        Leaf* food=nullptr;
        float nearest=reach*reach;
        for(auto& leaf:leaves) {
            if(!leaf.mass || leaf.fall) continue;
            const float gap=(leaf.rest-pos).lengthSquared();
            if(gap<=nearest) { nearest=gap; food=&leaf; }
        }
        if(!food) return 0;
        const auto amount=move(Litter,Scuds,std::min(desired,float(food->mass)));
        food->mass-=amount;
        if(amount) food->flash=9;
        return amount;
    }
    void seedFreshwater() {
        for(unsigned i=0;i<20;++i)
            fleas.add({.08f+.043f*i,.17f+.049f*((i*7)%11)},move(Plankton,Fleas,1160),i*2);
        for(unsigned i=0;i<5;++i)
            scuds.add({.14f+.18f*i,.82f+.03f*(i%4)},move(Litter,Scuds,800),i*8);
    }
    template<unsigned N>
    void forage(Colony<N>& group,Pool pool,const EcosystemState& s) {
        const bool bottom=pool==Scuds;
        auto source=bottom?Litter:Plankton;
        for(unsigned i=group.size;i-->0;) {
            auto& a=group.members[i];
            const float abundance=stock[source]/(stock[source]+60000.f);
            const auto food=bottom ? shred(a.position,180.f*abundance*s.environment.oxygen) :
                move(source,pool,98.f*abundance*s.environment.oxygen);
            group.eaten+=food;
            a.mass+=food;
            // Shredding releases finely divided nutrients, while grazers excrete litter.
            const auto waste=move(pool,bottom?Mineral:Litter,std::min(a.mass,bottom?47u:16u));
            a.mass-=waste;
            if(bottom) recycled+=waste;
            if(++a.age>(bottom?380u:130u)+a.id%71 || a.mass<(bottom?190u:280u)) {
                move(pool,Litter,a.mass);
                group.remove(i);
                continue;
            }
            const unsigned adult=bottom?1300u:1740u;
            if(a.mass>=adult && group.size<N && s.environment.oxygen>.41f) {
                const auto half=a.mass/2;
                a.mass-=half;
                group.add(a.position,half);
                ++group.born;
            } else if(a.mass>adult) a.mass-=move(pool,Litter,a.mass-adult);
        }
    }
    unsigned nearest(Vec2 fish,float radius) const {
        unsigned target=fleas.size;
        float range=radius*radius;
        const float cover=.09f+std::min(.13f,fraction(Plants)*1.7f);
        for(unsigned i=0;i<fleas.size;++i) {
            const auto& prey=fleas.members[i];
            if(prey.age<28 || prey.position.x<cover || prey.position.x>1.f-cover) continue;
            const auto d=(prey.position-fish).lengthSquared();
            if(d<range) { range=d; target=i; }
        }
        return target;
    }
    float hunt(Vec2 fish) {
        const unsigned target=nearest(fish,.064f);
        if(target==fleas.size) return 0;
        const auto mass=fleas.members[target].mass;
        fleas.remove(target);
        ++catches;
        preyMass+=mass;
        const auto waste=move(Fleas,Litter,mass*.35f);
        move(Fleas,Animals,mass-waste);
        consumed+=mass;
        return mass*.000001f;
    }
    void publish(ResourcePools& r) const {
        r.nutrients=fraction(Mineral);
        r.biofilm=fraction(Film);
        r.debris=fraction(Litter);
        r.feed[1].amount=fraction(Plankton);
    }
    float bite(ResourcePools& r,ResourcePool food,float desired) {
        if(food==ResourcePool::Pellets) return 0;
        const auto src=food==ResourcePool::Biofilm ? Film:Plankton;
        unsigned n=std::min(stock[src],unsigned(desired*1000000.f+.5f));
        const auto waste=n*44/100;
        move(src,Litter,float(waste));
        move(src,Animals,float(n-waste));
        consumed+=n;
        publish(r);
        return n*.000001f;
    }
    void step(EcosystemState& s) {
        const auto& e=s.environment;
        const float light=e.light*e.clarity;
        constexpr float dt=1.f/ticksPerSecond;
        const bool sea=s.habitat==HabitatType::Marine;
        if(!sea) {
            fleas.swim(s,false);
            settle();
            crawl();
            if(s.tick%ticksPerSecond==0) {
                forage(fleas,Fleas,s);
                forage(scuds,Scuds,s);
            }
        }
        move(Animals,Litter,(stock[Animals]-body*(s.size+broods))*.060f*dt);
        move(Plants,Litter,stock[Plants]*(.009f+.018f*(1-light))*dt);
        move(Film,Litter,stock[Film]*.018f*dt);
        move(Plankton,Litter,stock[Plankton]*.019f*dt);
        const float loose=float(stock[Litter]-reserved());
        recycled+=move(Litter,Mineral,std::min(loose,stock[Litter]*.17f*(.24f+.76f*e.oxygen)*dt));
        const float supply=stock[Mineral]*light*dt;
        produced+=move(Mineral,Plants,supply*.035f*std::max(0.f,1-fraction(Plants)/.24f));
        produced+=move(Mineral,Film,supply*(sea?.018f:.155f)*std::max(0.f,1-fraction(Film)/.18f));
        produced+=move(Mineral,Plankton,supply*.25f*std::max(0.f,1-fraction(Plankton)/.38f));
        publish(s.resources);
        auto& center=s.resources.feed[1].center;
        center+=(Vec2{.5f,.48f}+e.flow*.4f-center)*.003f;
    }
};

// Isolated from the CFCO save schema and from external feed/water commands.
class LivingTank {
    Ecosystem simulation_;
    NutrientCycle cycle_;
    struct Life { unsigned age{}, lifespan{}, stress{}; };
    std::array<Life,maxOrganisms> lives_{};
    // One developing offspring per lineage, including the simplified jellyfish stage.
    struct Brood { Vec2 nest{}; unsigned age{}; };
    std::array<Brood,unsigned(SpeciesId::Moon)+1> young_{};
    unsigned nextId_{};
    static unsigned limit(SpeciesId id) {
        switch(id) {
        case SpeciesId::Moon: return 5;
        case SpeciesId::Tetra: return 4;
        case SpeciesId::RiverSnail: return 2;
        default: return 3;
        }
    }
    void generations() {
        auto& s=simulation_.state_;
        using C=NutrientCycle;
        for(unsigned i=0;i<s.size;) {
            auto& life=lives_[i];
            const auto& o=s.organisms[i];
            if(o.energy<.04f || o.hunger>.96f || s.environment.oxygen<.22f) ++life.stress;
            else if(life.stress) --life.stress;
            if(++life.age<life.lifespan && life.stress<180) { ++i; continue; }
            cycle_.returned+=cycle_.move(C::Animals,C::Litter,C::body);
            ++cycle_.deaths;
            --s.size;
            s.organisms[i]=s.organisms[s.size];
            lives_[i]=lives_[s.size];
            s.organisms[s.size]={};
        }
        for(unsigned k=1;k<young_.size();++k) {
            auto& b=young_[k];
            if(!b.age) continue;
            if(++b.age>480) {
                cycle_.move(C::Animals,C::Litter,C::body);
                b={};
                --cycle_.broods;
                continue;
            }
            if(b.age<35 || s.environment.oxygen<.40f || s.size==maxOrganisms) continue;
            const auto species=SpeciesId(k);
            unsigned peers=0;
            for(unsigned j=0;j<s.size;++j) peers+=s.organisms[j].species==species;
            if(peers>=limit(species)) continue;
            const auto slot=s.size;
            simulation_.add(species,b.nest);
            s.organisms[slot].id=++nextId_;
            s.organisms[slot].energy=.60f;
            lives_[slot]={0,1440+unsigned(simulation_.randomUnit()*960),0};
            b={};
            --cycle_.broods;
            ++cycle_.births;
        }
        if(s.environment.oxygen<.47f || s.environment.light<.42f ||
           cycle_.stock[C::Animals]<(s.size+cycle_.broods+2)*C::body || (s.tick/ticksPerSecond)%17) return;
        for(unsigned i=0;i<s.size;++i) {
            auto& parent=s.organisms[i];
            if(lives_[i].age<120 || parent.energy<.52f || parent.hunger>.48f) continue;
            auto& b=young_[unsigned(parent.species)];
            const bool grazer=definition(parent.species)->diet==Diet::Grazer;
            if(b.age || cycle_.stock[grazer?C::Film:C::Plankton]<(grazer?32000u:44000u)) continue;
            b={parent.position,1};
            ++cycle_.broods;
            parent.energy-=.035f;
            break;
        }
    }
public:
    explicit LivingTank(HabitatType habitat=HabitatType::Freshwater,Profile profile=Profile::Embedded)
        :simulation_(habitat,profile) {
        auto& s=simulation_.state_;
        if(habitat==HabitatType::Freshwater) {
            cycle_.seedFreshwater();
            simulation_.add(SpeciesId::BlueDream,{.20f,.83f});
            simulation_.add(SpeciesId::RiverSnail,{.84f,.89f});
            if(profile==Profile::Embedded) {
                simulation_.add(SpeciesId::Tetra,{.72f,.27f});
                simulation_.add(SpeciesId::Guppy,{.76f,.52f});
            }
        }
        nextId_=s.size;
        for(unsigned i=0;i<s.size;++i) lives_[i]={150+109*i,1540+((i*197)%540),0};
        cycle_.publish(simulation_.state_.resources);
    }
    float growth(unsigned index) const { return std::min(1.f,lives_[index].age/120.f); }
    void setLight(bool on) { simulation_.state_.settings.lightLevel=on?1.f:0.f; }
    WorldSnapshot snapshot() const { return simulation_.snapshot(); }
    const NutrientCycle& cycle() const { return cycle_; }
    void step() {
        auto& s=simulation_.state_;
        ++s.tick;
        cycle_.step(s);
        const float previous=s.environment.oxygen;
        // Keep the sun synchronised with the 240-second clock over many generations.
        constexpr auto period=240*ticksPerSecond;
        s.environment.phase=.25f+float((s.tick-1)%period)/period;
        if(s.environment.phase>=1.f) s.environment.phase-=1.f;
        simulation_.updateEnvironment(0);
        auto& e=s.environment;
        const float photosynthesis=e.light*e.clarity*(.8f*cycle_.fraction(NutrientCycle::Plants)
            +s.resources.biofilm+s.resources.feed[1].amount);
        const float demand=.0016f+.00031f*s.size+.0075f*s.resources.debris
                          +.000009f*cycle_.fleas.size+.000034f*cycle_.scuds.size;
        // Bounded gas index, with passive surface agitation and light-dependent production.
        const float flux=.032f*photosynthesis*(1.f-previous)+(.011f+.006f*e.flow.length())*(.78f-previous)-demand*previous;
        e.oxygen=std::clamp(previous+flux/ticksPerSecond,0.f,1.f);
        simulation_.updateOrganisms(nullptr,&cycle_);
        if(s.tick%ticksPerSecond==0) {
            generations();
            cycle_.publish(s.resources);
        }
    }
};
}
