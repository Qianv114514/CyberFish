#include "cyberfish/ecosystem.hpp"
#include "cyberfish/living_tank.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace cyberfish::eco {
namespace {
constexpr float dt=static_cast<float>(SimulationClock::step);
constexpr float tau=6.28318530718F;
constexpr HabitatProfile freshwater{HabitatType::Freshwater,240,.94F,.76F,.56F,{.12F,-.02F},.30F,.25F};
constexpr HabitatProfile marine{HabitatType::Marine,240,.97F,.82F,.49F,{.26F,.04F},.12F,.18F};
struct CycleRates {
    float filmGrowth, planktonGrowth, mineralization, nutrientExchange, settling, aeration;
};
constexpr CycleRates planted{.058F,.153F,.061F,.047F,.023F,.106F};
constexpr CycleRates ocean{.042F,.178F,.074F,.039F,.015F,.128F};
const CycleRates& cycle(HabitatType habitat) noexcept {
    return habitat==HabitatType::Marine ? ocean:planted;
}
constexpr SpeciesDefinition registry[] = {
    {SpeciesId::Tetra,"Neon tetra",HabitatType::Freshwater,Diet::Omnivore,.074F,.58F,.57F,.33F,
     "fish/tetra.png","tetra","CyberFish original",1},
    {SpeciesId::Guppy,"Guppy",HabitatType::Freshwater,Diet::Omnivore,.085F,.72F,.61F,.32F,
     "fish/guppy.png","guppy","CyberFish original",1},
    {SpeciesId::Clownfish,"Clownfish",HabitatType::Marine,Diet::Omnivore,.065F,.60F,.51F,.36F,
     "fish/clownfish.png","clownfish","CyberFish original",1},
    {SpeciesId::BlueDream,"Blue Dream",HabitatType::Freshwater,Diet::Grazer,.026F,.40F,.52F,.30F,
     "habitats/blue_dream.png","blueDream","CyberFish original",1},
    {SpeciesId::RiverSnail,"Freshwater snail",HabitatType::Freshwater,Diet::Grazer,.012F,.43F,.53F,.26F,
     "habitats/river_snail.png","riverSnail","CyberFish original",1},
    {SpeciesId::Moon,"Moon jellyfish",HabitatType::Marine,Diet::Filter,.018F,.44F,.47F,.35F,
     "habitats/moon.png","moon","tevy v1 LOD0, CC0 1.0; CyberFish animation edits",1},
};
float unit(float v) noexcept { return std::clamp(v,0.F,1.F); }
bool in(float v,float lo,float hi) noexcept { return std::isfinite(v) && v>=lo && v<=hi; }
bool norm(Vec2 p) noexcept { return in(p.x,0,1) && in(p.y,0,1); }
bool flow(Vec2 p) noexcept { return p.isFinite() && p.lengthSquared()<=1.00001F; }
float wrap(float p) noexcept {
    const float result=p-std::floor(p);
    return result<1 ? result:0;
}
float toward(float a,float b,float f) noexcept {
    return std::abs(a-b)<1e-6F ? b:a+(b-a)*f;
}
float sunlight(float phase) noexcept {
    return .16F+.84F*(.5F+.5F*std::cos(tau*(phase-.25F)));
}
using Pool=ResourcePool;
constexpr auto index(Pool pool) noexcept { return static_cast<std::size_t>(pool); }

template<class Pools> auto* storage(Pools& pools, Pool where) noexcept {
    switch (where) {
        case Pool::Pellets: return &pools.feed[0].amount;
        case Pool::Plankton: return &pools.feed[1].amount;
        case Pool::Biofilm: return &pools.biofilm;
        case Pool::Debris: return &pools.debris;
        case Pool::Nutrients: return &pools.nutrients;
        default: return static_cast<decltype(&pools.biofilm)>(nullptr);
    }
}

float moveResource(ResourcePools& pools,Pool from,Pool to,float proposed,ResourceLedger* audit) noexcept {
    auto* source=storage(pools,from);
    auto* target=storage(pools,to);
    float moved=proposed;
    if (source) moved=std::min(moved,*source);
    if (target) moved=std::min(moved,1.F-*target);
    if (moved<=0) return 0;
    if (source) {
        const float previous=*source;
        *source=unit(previous-moved);
        if (audit) audit->rounding[index(from)]+=double(*source)-previous+moved;
    }
    if (target) {
        const float previous=*target;
        *target=unit(previous+moved);
        if (audit) audit->rounding[index(to)]+=double(*target)-previous-moved;
    }
    if (audit) audit->transfers[index(from)][index(to)]+=moved;
    return moved;
}

// Food uptake lowers the pool regardless of whether all waste fits in the debris pool.
float eat(ResourcePools& pools,Pool from,float available,ResourceLedger* audit) noexcept {
    const float bite=std::min(amount(pools,from),available);
    const float waste=moveResource(pools,from,Pool::Debris,bite*.44F,audit);
    return waste+moveResource(pools,from,Pool::Outside,bite-waste,audit);
}

// Stable per individual, reconstructed from values already stored in CFCO v1.
float temperament(std::uint64_t seed,std::uint32_t id) noexcept {
    auto bits=static_cast<std::uint32_t>(seed^(seed>>32))^(id*0x9e3779b9U);
    bits=(bits^(bits>>16))*0x85ebca6bU;
    bits=(bits^(bits>>13))*0xc2b2ae35U;
    return static_cast<float>((bits^(bits>>16)) & 255U)*(1.F/255.F);
}

Behavior chooseBehavior(const OrganismState& o,const SpeciesDefinition& species,
                        const EnvironmentState& e,float activity,float current,
                        bool food,float individual,bool stopOnSubstrate) noexcept {
    if (e.oxygen<species.lowOxygen ||
        (o.behavior==Behavior::Shelter &&
         (e.oxygen<species.lowOxygen+.05F || o.behaviorSeconds<.65F)))
        return Behavior::Shelter;
    if (o.species==SpeciesId::BlueDream && current>.86F &&
        ((o.behavior==Behavior::Startled && o.behaviorSeconds<.32F) ||
         (o.behavior!=Behavior::Startled && o.behaviorSeconds>1.1F)))
        return Behavior::Startled;

    if (stopOnSubstrate && o.energy>.34F && o.hunger<.58F) return Behavior::Rest;

    const bool wasFeeding=o.behavior==Behavior::Forage;
    const float hungerGate=.336F+.028F*individual-(wasFeeding?.015F:0.F);
    if (food && (o.hunger>hungerGate || o.energy<(wasFeeding?.415F:.4F))) return Behavior::Forage;
    if (species.diet==Diet::Filter) return Behavior::Drift;
    if (activity<(o.behavior==Behavior::Rest?.34F:.30F)) return Behavior::Rest;
    return Behavior::Move;
}

struct FishNeighbors {
    Vec2 centerOffset{}, velocity{}, separation{};
    unsigned schoolCount{};
    bool close{};
};

class FishGrid {
public:
    FishGrid(const std::array<OrganismState,maxOrganisms>& previous,unsigned size) noexcept
        : previous_(previous) {
        for (unsigned i=0;i<size;++i) {
            const auto& fish=previous[i];
            if (definition(fish.species)->diet!=Diet::Omnivore) continue;
            auto& head=heads_[cell(fish.position.y)*columns+cell(fish.position.x)];
            next_[i]=head;
            head=static_cast<std::uint8_t>(i+1);
            if (fish.group==static_cast<std::uint8_t>(fish.species)) {
                const auto group=groupIndex(fish.species);
                centers_[group]+=fish.position;
                ++counts_[group];
            }
        }
    }

    FishNeighbors neighbors(unsigned at) const noexcept {
        const auto& fish=previous_[at];
        FishNeighbors result{};
        constexpr float radius=.24F;
        const auto p=fish.position;
        for (int y=cell(p.y-radius);y<=cell(p.y+radius);++y) {
            for (int x=cell(p.x-radius);x<=cell(p.x+radius);++x) {
                for (unsigned entry=heads_[y*columns+x];entry;entry=next_[entry-1]) {
                    if (entry==at+1) continue;
                    const auto& other=previous_[entry-1];
                    const auto delta=other.position-p;
                    const float squared=delta.lengthSquared();
                    if (squared>radius*radius) continue;
                    if (other.species==fish.species && other.group==fish.group) {
                        result.centerOffset+=delta;
                        result.velocity+=other.velocity;
                        ++result.schoolCount;
                    }
                    if (squared>=.075F*.075F) continue;
                    result.close|=squared<.044F*.044F;
                    result.separation+=squared<.000001F
                        ? Vec2{fish.id<other.id ? -.08F:.08F,0}
                        : delta*(-.006F/(squared+.0013F));
                }
            }
        }
        return result;
    }

    Vec2 rejoin(const OrganismState& fish) const noexcept {
        if (fish.group!=static_cast<std::uint8_t>(fish.species)) return {};
        const auto group=groupIndex(fish.species);
        const auto n=counts_[group];
        if (n<2) return {};
        return (centers_[group]-fish.position*static_cast<float>(n))*(.15F/(n-1));
    }

private:
    static constexpr int columns=5;
    static int cell(float coordinate) noexcept {
        return std::clamp(static_cast<int>(coordinate*columns),0,columns-1);
    }
    static unsigned groupIndex(SpeciesId id) noexcept {
        return static_cast<unsigned>(id)-static_cast<unsigned>(SpeciesId::Tetra);
    }
    const std::array<OrganismState,maxOrganisms>& previous_;
    std::array<std::uint8_t,columns*columns> heads_{};
    std::array<std::uint8_t,maxOrganisms> next_{};
    std::array<Vec2,3> centers_{};
    std::array<unsigned,3> counts_{};
};

float wallSteering(float position,float lo,float hi,float margin) noexcept {
    return (std::max(0.F,lo+margin-position)-std::max(0.F,position-(hi-margin)))*1.65F;
}
}

float amount(const ResourcePools& pools, ResourcePool pool) noexcept {
    const auto* value=storage(pools,pool);
    return value ? *value:0.F;
}
double ResourceLedger::net(ResourcePool pool) const noexcept {
    const auto at=index(pool);
    if (at>=ledgerCount) return 0;
    double total=at<resourceCount ? rounding[at]:0.;
    for (std::size_t other=0;other<ledgerCount;++other)
        total+=transfers[other][at]-transfers[at][other];
    return total;
}

const HabitatProfile* habitatProfile(HabitatType t) noexcept {
    switch (t) {
        case HabitatType::Freshwater: return &freshwater;
        case HabitatType::Marine: return &marine;
    }
    return nullptr;
}
const SpeciesDefinition* definition(SpeciesId id) noexcept {
    for (const auto& d:registry) if (d.id==id) return &d;
    return nullptr;
}
bool canInhabit(SpeciesId id, HabitatType t) noexcept {
    const auto* d=definition(id);
    return d && d->habitat==t;
}
bool validCommand(const InteractionCommand& c) noexcept {
    if (!c.point.isFinite() || !std::isfinite(c.value) || !std::isfinite(c.phase)) return false;
    if (c.food!=FoodType::Pellets && c.food!=FoodType::Plankton) return false;
    switch (c.kind) {
        case CommandKind::Feed: return norm(c.point) && in(c.value,.005F,1);
        case CommandKind::Light: return in(c.value,0,1) && (c.phase==-1 || in(c.phase,0,1));
        case CommandKind::Flow: return flow(c.point);
        case CommandKind::WaterChange: return in(c.value,.01F,.85F);
        case CommandKind::Pause: return c.value==0 || c.value==1;
        case CommandKind::Speed: return in(c.value,.5F,4);
        case CommandKind::FeedPreference: return in(c.value,.08F,1);
    }
    return false;
}

StateError validate(const EcosystemState& s) noexcept {
    constexpr auto invalid=StateError::Invalid;
    const auto& p=s.settings;
    if (!habitatProfile(s.habitat) || !s.worldId || !s.rng || !s.size || s.size>maxOrganisms ||
        (s.profile!=Profile::Desktop && s.profile!=Profile::Embedded) ||
        !in(p.lightLevel,0,1) || (p.targetPhase!=-1 && !in(p.targetPhase,0,1)) ||
        !flow(p.targetFlow) || !in(p.pendingWaterChange,0,1) || !in(p.speed,.5F,4) ||
        !in(p.amount,.08F,1) || (p.food!=FoodType::Pellets && p.food!=FoodType::Plankton) ||
        s.lastCommand.tick>s.tick || (s.lastCommand.sequence && !validCommand(s.lastCommand.command))) return invalid;
    const auto& e=s.environment;
    if (!in(e.phase,0,1) || e.phase==1 || !in(e.light,0,1) || !flow(e.flow)
        || !in(e.oxygen,0,1) || !in(e.clarity,0,1) || !in(e.temperature,0,1)) return invalid;
    const auto& r=s.resources;
    if (!in(r.biofilm,0,1) || !in(r.debris,0,1) || !in(r.nutrients,0,1)) return invalid;
    for (const auto& f:r.feed) if (!in(f.amount,0,1) || !norm(f.center)) return invalid;
    for (unsigned i=0;i<s.size;++i) {
        const auto& o=s.organisms[i];
        const auto* d=definition(o.species);
        if (!d) return StateError::UnknownSpecies;
        if (!canInhabit(o.species,s.habitat)) return StateError::IncompatibleSpecies;
        if (o.artRevision!=d->artRevision) return StateError::MissingResource;
        if (!o.id || !norm(o.position) || !flow(o.velocity) || !in(o.energy,0,1) || !in(o.hunger,0,1) ||
            !in(o.health,0,1) || !in(o.phase,0,1) || o.phase==1 || !in(o.behaviorSeconds,0,240) ||
            static_cast<unsigned>(o.behavior)>static_cast<unsigned>(Behavior::Drift)) return invalid;
        for (unsigned j=0;j<i;++j) if (s.organisms[j].id==o.id) return invalid;
    }
    return StateError::None;
}
unsigned SimulationClock::consume(double elapsed,float speed) noexcept {
    if (!std::isfinite(elapsed) || elapsed<=0 || !in(speed,.5F,4)) return 0;
    remainder_+=std::min(elapsed,.25)*speed;
    const auto n=std::min(maxSteps,static_cast<unsigned>((remainder_+1e-10)/step));
    remainder_=std::max(0.0,remainder_-step*n);
    return n;
}
Ecosystem::Ecosystem(HabitatType habitat,Profile profile,std::uint64_t seed) noexcept {
    const auto* selected=habitatProfile(habitat);
    const auto& h=selected ? *selected : freshwater;
    state_.habitat=h.type;
    state_.profile=profile==Profile::Embedded ? Profile::Embedded : Profile::Desktop;
    state_.seed=seed;
    state_.rng=seed ? seed : 0x9E3779B97F4A7C15ULL;
    state_.worldId=state_.rng^(static_cast<std::uint64_t>(h.type)<<61);
    if (!state_.worldId) state_.worldId=static_cast<unsigned>(h.type);
    state_.environment={.25F,1,h.flow,h.clarity,h.oxygen,h.temperature};
    state_.settings.targetFlow=h.flow;
    if (h.type==HabitatType::Marine) state_.settings.food=FoodType::Plankton;
    state_.resources.biofilm=h.biofilm;
    state_.resources.nutrients=h.nutrients;
    state_.resources.feed[1].center={.5F,.52F};
    if (h.type==HabitatType::Marine) {
        add(SpeciesId::Moon,{.78F,.58F});
        add(SpeciesId::Moon,{.60F,.30F});
        add(SpeciesId::Moon,{.27F,.55F});
    } else {
        const unsigned count=state_.profile==Profile::Desktop ? 3 : 2;
        for (unsigned i=0;i<count;++i) {
            add(SpeciesId::Tetra,{.23F+i*.15F,.29F+i*.045F});
            add(SpeciesId::Guppy,{.39F+i*.14F,.55F-i*.045F});
        }
        add(SpeciesId::BlueDream,{.45F,.86F});
        add(SpeciesId::RiverSnail,{.68F,.88F});
    }
}
float Ecosystem::randomUnit() noexcept {
    state_.rng^=state_.rng>>12;
    state_.rng^=state_.rng<<25;
    state_.rng^=state_.rng>>27;
    return static_cast<float>((state_.rng*0x2545F4914F6CDD1DULL)>>40)*(1.F/16777216.F);
}
void Ecosystem::add(SpeciesId species,Vec2 position) noexcept {
    if (state_.size>=maxOrganisms || !canInhabit(species,state_.habitat)) return;
    auto& o=state_.organisms[state_.size++];
    o.id=state_.size;
    o.species=species;
    o.artRevision=definition(species)->artRevision;
    o.position=position;
    o.phase=randomUnit();
    o.group=definition(species)->diet==Diet::Omnivore ? static_cast<std::uint8_t>(species) : 0;
    o.velocity={randomUnit()>.5F ? .028F : -.028F,0};
    if (species==SpeciesId::Moon) o.behavior=Behavior::Drift;
}
unsigned Ecosystem::advance(double elapsed,ResourceLedger* audit) noexcept {
    if (state_.settings.paused) return 0;
    const auto steps=clock_.consume(elapsed,state_.settings.speed);
    for (unsigned i=0;i<steps;++i) {
        if (state_.tick==std::numeric_limits<std::uint64_t>::max()) return i;
        ++state_.tick;
        const float exchanged=updateResources(audit);
        updateEnvironment(exchanged);
        updateOrganisms(audit);
    }
    return steps;
}
StateError Ecosystem::restore(const EcosystemState& s) noexcept {
    const auto result=validate(s);
    if (result==StateError::None) {
        state_=s;
        clock_.clear();
    }
    return result;
}
bool Ecosystem::apply(InteractionCommand c,ResourceLedger* audit) noexcept {
    if (!validCommand(c) || state_.lastCommand.sequence==std::numeric_limits<std::uint64_t>::max()) return false;
    auto& s=state_.settings;
    switch (c.kind) {
        case CommandKind::Feed: {
            const auto slot=static_cast<unsigned>(c.food);
            auto& pools=state_.resources;
            auto& f=pools.feed[slot];
            const auto previous=f.amount;
            const auto added=moveResource(pools,Pool::Outside,slot ? Pool::Plankton:Pool::Pellets,c.value,audit);
            if (audit) audit->rejectedFeed[slot]+=double(c.value)-added;
            if (added>0) {
                f.center=(f.center*previous+c.point*added)/f.amount;
                f.center={unit(f.center.x),unit(f.center.y)};
            }
            break;
        }
        case CommandKind::Light: s.lightLevel=c.value; s.targetPhase=c.phase; break;
        case CommandKind::Flow: s.targetFlow=c.point.limited(1); break;
        case CommandKind::WaterChange: s.pendingWaterChange=unit(s.pendingWaterChange+c.value); break;
        case CommandKind::Pause: s.paused=c.value!=0; clock_.clear(); break;
        case CommandKind::Speed: s.speed=c.value; break;
        case CommandKind::FeedPreference: s.food=c.food; s.amount=c.value; break;
    }
    state_.lastCommand={state_.lastCommand.sequence+1,state_.tick,c};
    return true;
}
bool Ecosystem::replay(const CommandRecord& event) noexcept {
    return event.tick==state_.tick && event.sequence && event.sequence==state_.lastCommand.sequence+1 &&
        apply(event.command);
}
float Ecosystem::updateResources(ResourceLedger* audit) noexcept {
    auto& r=state_.resources;
    const auto& env=state_.environment;
    const auto& habitat=*habitatProfile(state_.habitat);
    const auto& rates=cycle(state_.habitat);
    const float current=env.flow.length();
    const float light=env.light*(.28F+.72F*env.clarity);
    for (std::size_t i=0;i<r.feed.size();++i) {
        auto& f=r.feed[i];
        const float settle=(i==0 ? rates.settling*(1.22F-.82F*current):.008F*(1.20F-.66F*current));
        moveResource(r,i==0 ? Pool::Pellets:Pool::Plankton,Pool::Debris,f.amount*settle*dt,audit);
        const Vec2 advection=env.flow*(dt*.028F);
        const Vec2 mixing=(Vec2{.5F,.54F}-f.center)*(dt*(i==0?.02F:.075F)*(1.F+current));
        const Vec2 next=f.center+advection+mixing;
        f.center={unit(next.x),unit(next.y+(i==0 ? settle*dt:0.F))};
    }
    const float mineral=r.debris*rates.mineralization*(.18F+.82F*env.oxygen)*dt;
    moveResource(r,Pool::Debris,Pool::Nutrients,mineral*.86F,audit);
    moveResource(r,Pool::Debris,Pool::Outside,mineral*.14F+r.debris*.002F*(1-current)*dt,audit);

    const float film=r.biofilm;
    moveResource(r,Pool::Nutrients,Pool::Biofilm,r.nutrients*rates.filmGrowth*light*(1-film)*dt,audit);
    moveResource(r,Pool::Biofilm,Pool::Debris,film*(.0035F+.011F*(1-light))*dt,audit);
    const float planktonCapacity=.72F-r.feed[1].amount;
    const float newPlankton=r.nutrients*rates.planktonGrowth*light*std::max(0.F,planktonCapacity)*dt;
    moveResource(r,Pool::Nutrients,Pool::Plankton,newPlankton,audit);

    // Mineral exchange with the simplified, untracked substrate/water boundary.
    const float mineralExchange=(habitat.nutrients-r.nutrients)*rates.nutrientExchange*dt;
    if (mineralExchange>0) {
        const float added=moveResource(r,Pool::Outside,Pool::Nutrients,mineralExchange,audit);
        if (audit) audit->habitatNutrientsIn+=added;
    } else {
        const float removed=moveResource(r,Pool::Nutrients,Pool::Outside,-mineralExchange,audit);
        if (audit) audit->habitatNutrientsOut+=removed;
    }

    auto& pending=state_.settings.pendingWaterChange;
    const float exchanged=std::min(pending,.15F*dt);
    pending=unit(pending-exchanged);
    if (exchanged>0) {
        for (auto pool:{Pool::Pellets,Pool::Plankton,Pool::Debris}) {
            const float fraction=pool==Pool::Pellets?.25F:pool==Pool::Plankton?.64F:1.F;
            const float removed=moveResource(r,pool,Pool::Outside,amount(r,pool)*exchanged*fraction,audit);
            if (audit) audit->maintenanceOut[index(pool)]+=removed;
        }
        const float difference=(habitat.nutrients-r.nutrients)*exchanged;
        if (difference>0) {
            const float added=moveResource(r,Pool::Outside,Pool::Nutrients,difference,audit);
            if (audit) audit->maintenanceNutrientsIn+=added;
        } else {
            const float removed=moveResource(r,Pool::Nutrients,Pool::Outside,-difference,audit);
            if (audit) audit->maintenanceOut[index(Pool::Nutrients)]+=removed;
        }
    }
    return exchanged;
}
void Ecosystem::updateEnvironment(float exchanged) noexcept {
    auto& e=state_.environment;
    const auto& s=state_.settings;
    const auto& r=state_.resources;
    const auto& h=*habitatProfile(state_.habitat);
    if (s.targetPhase<0) e.phase=wrap(e.phase+dt/h.daySeconds);
    else e.phase=wrap(e.phase+(wrap(s.targetPhase-e.phase+.5F)-.5F)*.037F);
    e.light=unit(toward(e.light,sunlight(e.phase)*s.lightLevel,.022F));
    e.flow=(e.flow+(s.targetFlow-e.flow)*.034F).limited(1);
    const float clear=unit(h.clarity-r.debris*.58F-r.feed[0].amount*.19F-r.feed[1].amount*.26F-
                           std::max(0.F,r.nutrients-h.nutrients)*.14F);
    const float productive=e.light*(.28F+.72F*e.clarity);
    const float oxygen=unit(h.oxygen+.155F*productive*r.biofilm+.055F*productive*r.feed[1].amount
                            -r.debris*.54F-.07F*r.feed[0].amount-state_.size*.009F
                            +cycle(state_.habitat).aeration*e.flow.length());
    e.clarity=unit(toward(toward(e.clarity,clear,.014F),h.clarity,exchanged*.85F));
    e.oxygen=unit(toward(toward(e.oxygen,oxygen,.015F),h.oxygen,exchanged*.62F));
    e.temperature=unit(toward(e.temperature,h.temperature+(e.light-.5F)*.08F,.002F));
}
void Ecosystem::updateOrganisms(ResourceLedger* audit,NutrientCycle* closed) noexcept {
    const auto previous=state_.organisms;
    const FishGrid shoal(previous,state_.size);
    const auto& e=state_.environment;
    const float current=e.flow.length();
    const float orbit=static_cast<float>(state_.tick%(160*ticksPerSecond))*
        (tau/(160*ticksPerSecond));
    auto& r=state_.resources;
    for (unsigned i=0;i<state_.size;++i) {
        auto& o=state_.organisms[i];
        const auto& d=*definition(o.species);
        const bool bottom=d.diet==Diet::Grazer, moon=d.diet==Diet::Filter;
        auto& feed=r.feed[moon ? 1 : 0];
        const float activity=unit((1-std::abs(e.light-d.preferredLight)*1.20F)*
            (.35F+.65F*e.oxygen)*(1-std::abs(e.temperature-d.preferredTemperature)));
        const float individual=temperament(state_.seed,o.id);
        const bool available=feed.amount>.013F || (bottom ? r.biofilm>.025F:r.feed[1].amount>.014F)
            || (closed && d.diet==Diet::Omnivore && closed->fleas.size);
        const bool fish=d.diet==Diet::Omnivore;
        const bool shrimp=o.species==SpeciesId::BlueDream;
        const float substrate=bottom ? orbit*(shrimp?9.F:5.F)+individual*tau:0.F;
        const bool stopOnSubstrate=bottom && (std::cos(substrate)>.91F ||
             (o.behavior==Behavior::Rest && o.behaviorSeconds<.85F));
        const auto nearby=fish ? shoal.neighbors(i):FishNeighbors{};
        auto action=chooseBehavior(o,d,e,activity,current,available,individual,stopOnSubstrate);
        if (fish && (nearby.close || (o.behavior==Behavior::Startled && o.behaviorSeconds<.25F)))
            action=Behavior::Startled;
        o.behaviorSeconds=action==o.behavior ? std::min(240.F,o.behaviorSeconds+dt) : 0;
        o.behavior=action;
        float consumed=0;
        if (action==Behavior::Forage) {
            const auto take=[&](Pool pool,float quantity) {
                return closed ? closed->bite(r,pool,quantity) : eat(r,pool,quantity,audit);
            };
            const float reach=(bottom?.17F:.20F)*(.65F+.35F*e.clarity)+.052F*current;
            if (closed && fish && state_.tick%5==0) consumed=closed->hunt(o.position);
            if (!closed && !moon && distance(o.position,feed.center)<reach)
                consumed=take(Pool::Pellets,.024F*dt);
            if (consumed==0 && bottom) {
                consumed=take(Pool::Biofilm,.010F*dt);
            } else if (consumed==0) {
                const auto& plankton=r.feed[1];
                const float access=(.62F+.28F*current)+.10F*(1-unit(distance(o.position,plankton.center)));
                const float density=plankton.amount/(.045F+plankton.amount);
                consumed=take(Pool::Plankton,(moon?.015F:.013F)*dt*access*density);
            }
        }
        if(closed && fish) closed->fishIntake+=unsigned(consumed*1000000.f+.5f);
        const float assimilation=moon ? 2.18F-.60F*o.energy:1.9F;
        o.energy=unit(o.energy+consumed*assimilation-dt*(.0019F+.0011F*activity));
        o.hunger=unit(o.hunger-consumed*2.9F+dt*(.0035F+.0012F*activity));
        o.health=unit(toward(o.health,.44F+.39F*e.oxygen+.17F*o.energy,.002F));
        Vec2 target{};
        float response=.14F;
        float limit=.15F;
        float rhythm=.36F+.6F*activity;
        constexpr float left=.08F,right=.92F;
        const float low=bottom?.84F:.13F,high=bottom?.91F:.80F;
        if (moon) {
            const unsigned layer=(o.id-1)%3;
            constexpr Vec2 anchors[]{{.78F,.58F},{.60F,.30F},{.27F,.55F}};
            const float contraction=.5F+.5F*std::cos(tau*(o.phase-.14F));
            const float thrust=contraction*contraction*(.020F+.011F*individual);
            const float slow=action==Behavior::Shelter ? .55F:1.F;
            const auto anchor=anchors[layer]+Vec2{.068F*std::sin(orbit*3+individual*tau),
                                                  .049F*std::cos(orbit*2+individual*tau)};
            target=(anchor-o.position)*.097F+e.flow*(.038F+.02F*layer);
            target+=Vec2{thrust*std::sin(orbit*4+individual*tau)*.38F,.005F-thrust}*slow;
            if (action==Behavior::Forage) target+=(feed.center-o.position)*(.016F*feed.amount);
            response=.065F+.022F*individual;
            limit=.052F;
            rhythm=(.37F+.09F*layer+.05F*individual)*(.83F+.25F*activity)*slow;
        } else if (bottom) {
            const float lane=shrimp ? .861F+.010F*std::sin(substrate):.883F;
            const float fore=shrimp ? .18F:.10F;
            const float destination=(shrimp?.44F:.65F)+fore*std::sin(substrate);
            target={std::clamp((destination-o.position.x)*.25F,-d.cruise,d.cruise),
                    (lane-o.position.y)*.42F};
            if (action==Behavior::Forage) {
                target=target*.52F;
                if (feed.amount>.04F && feed.center.y>.72F) target.x+=(feed.center.x-o.position.x)*.057F;
            }
            if (action==Behavior::Rest || action==Behavior::Shelter) target={};
            if (action==Behavior::Startled) {
                const float direction=std::abs(e.flow.x)>.12F ? -e.flow.x : .5F-o.position.x;
                target={std::copysign(.13F,direction),(low+.012F-o.position.y)*.55F};
            }
            response=shrimp ? (action==Behavior::Startled?.26F:.145F):.075F;
            limit=action==Behavior::Startled?.14F:shrimp?.035F:.018F;
            rhythm=action==Behavior::Startled ? 1.7F : .075F+o.velocity.length()*(shrimp?22.F:24.F);
        } else {
            const float explore=std::sin(orbit*7+individual*tau);
            const float base=d.cruise*(.58F+.22F*individual)*(.74F+.34F*activity);
            const float heading=orbit*11+static_cast<unsigned>(o.species)*.82F+individual*1.7F;
            target={std::cos(heading)*base,std::sin(orbit*9+individual*4.1F)*(.036F+.009F*explore)};
            if (nearby.schoolCount) {
                const float follow=(explore>.65F ? .48F:1.F)/nearby.schoolCount;
                target+=nearby.centerOffset*(.32F*follow)+nearby.velocity*(.36F*follow);
            } else {
                target+=shoal.rejoin(o)*.72F;
            }
            if (closed && action==Behavior::Forage) {
                const auto targetId=closed->nearest(o.position,.21f);
                if(targetId<closed->fleas.size)
                    target+=(closed->fleas.members[targetId].position-o.position)*.66f;
            } else if (action==Behavior::Forage && feed.amount>.02F) {
                const auto delta=feed.center-o.position;
                const auto& command=state_.lastCommand;
                const bool prepared=!command.sequence || command.command.kind!=CommandKind::Feed ||
                    state_.tick-command.tick>=static_cast<std::uint64_t>(individual*18);
                const float visible=.30F+.15F*e.clarity;
                if (prepared && delta.lengthSquared()<visible*visible)
                    target+=delta.limited(.22F)*(.26F+.12F*individual);
            }
            if (action==Behavior::Shelter) target=(Vec2{.5F,.32F}-o.position)*.077F;
            if (action==Behavior::Rest) target=target*.32F;
            if (action==Behavior::Startled) target=target*.34F;
            target+=nearby.separation+e.flow*.017F;
            response=(action==Behavior::Startled?.19F:.10F)+.04F*individual;
        }
        // Keep V1 travel bounds. Stronger pre-wall steering gives large bells more inset.
        target+=Vec2{wallSteering(o.position.x,left,right,moon?.132F:.095F),
                     wallSteering(o.position.y,low,high,bottom?.005F:.080F)};
        o.velocity=(o.velocity+(target.limited(limit)-o.velocity)*response).limited(limit);
        o.position+=o.velocity*dt;
        if ((o.position.x<left && o.velocity.x<0) || (o.position.x>right && o.velocity.x>0)) o.velocity.x=0;
        if ((o.position.y<low && o.velocity.y<0) || (o.position.y>high && o.velocity.y>0)) o.velocity.y=0;
        o.position={std::clamp(o.position.x,left,right),std::clamp(o.position.y,low,high)};
        o.phase=wrap(o.phase+dt*rhythm);
    }
}
} // namespace cyberfish::eco
