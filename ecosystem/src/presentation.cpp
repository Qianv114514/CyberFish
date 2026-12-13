#include "cyberfish/ecosystem_presentation.hpp"
#include <cmath>

namespace cyberfish::eco {
namespace {
SimulationConfig backdropConfig(HabitatType habitat,Profile profile) {
    SimulationConfig config;
    config.habitat=habitat==HabitatType::Marine ? Habitat::Marine : Habitat::Freshwater;
    config.fishCount=0; config.maxFish=1; config.maxFood=1;
    if (profile==Profile::Embedded) {
        config.flowColumns=config.flowRows=16;
        config.maxAmbientParticles=48;
        config.effectCeiling=EffectQuality::Low;
    }
    return config;
}
FishState fishBehavior(Behavior state) {
    switch (state) {
        case Behavior::Forage: return FishState::SeekFood;
        case Behavior::Rest: case Behavior::Shelter: return FishState::Rest;
        case Behavior::Startled: return FishState::Flee;
        default: return FishState::Cruise;
    }
}
}
Presentation::Presentation(HabitatType habitat,Profile profile) : background_(backdropConfig(habitat,profile)) {}
void Presentation::update(const WorldSnapshot& snapshot,unsigned ticks,float fraction,
                          const EcosystemState* previous) noexcept {
    const auto& s=snapshot.state();
    const auto& e=s.environment;
    const float side=240;
    brightness_=.48F+e.light*.52F;
    clarity_=e.clarity;
    time_=static_cast<float>(s.tick % (3600*ticksPerSecond))/ticksPerSecond;
    background_.environment().lockPhase(e.phase);
    background_.setTilt(e.flow);
    if (ticks) background_.advance(ticks*SimulationClock::step);
    fishCount_=animalCount_=foodCount_=0;
    const float blend=std::clamp(fraction,0.F,1.F);
    const bool interpolating=previous && previous->tick<s.tick && previous->size==s.size && blend<1;
    for (unsigned i=0;i<s.size;++i) {
        const auto& o=s.organisms[i];
        auto pos=o.position;
        auto velocity=o.velocity;
        float phase=o.phase;
        if (interpolating && previous->organisms[i].id==o.id) {
            const auto& prior=previous->organisms[i];
            if (s.tick-previous->tick==1) {
                pos=prior.position+(o.position-prior.position)*blend;
                velocity=prior.velocity+(o.velocity-prior.velocity)*blend;
                const float traveled=o.phase-prior.phase;
                phase=prior.phase+(traveled-std::round(traveled))*blend;
                phase-=std::floor(phase);
            } else {
                // Catch-up frames know the last velocity, but lack adjacent snapshots.
                pos=pos-velocity*((1-blend)*static_cast<float>(SimulationClock::step));
            }
        }
        pos=pos*side;
        switch (o.species) {
            case SpeciesId::Tetra: case SpeciesId::Guppy: case SpeciesId::Clownfish: {
#ifdef CYBERFISH_PRISM_MOTION
                auto& pose=swim_[fishCount_];
                const auto priorId=fish_[fishCount_].id;
                if (velocity.lengthSquared()>0.000001F) {
                    const auto aim=velocity.normalized();
                    if (priorId!=o.id) {
                        pose.heading=aim;
                        pose.turn=0;
                    } else if (ticks) {
                        const float cross=pose.heading.x*aim.y-pose.heading.y*aim.x;
                        const float dot=pose.heading.x*aim.x+pose.heading.y*aim.y;
                        const float error=std::atan2(cross,dot);
                        const float step=std::clamp(error,-.26F,.26F);
                        const float cosine=std::cos(step);
                        const float sine=std::sin(step);
                        pose.heading={pose.heading.x*cosine-pose.heading.y*sine,
                                      pose.heading.x*sine+pose.heading.y*cosine};
                        pose.turn=std::clamp(error,-.8F,.8F);
                    }
                } else if (priorId!=o.id) {
                    pose={};
                } else if (ticks) {
                    pose.turn*=.65F;
                }
                pose.phase=phase;
#endif
                auto& f=fish_[fishCount_++];
                f.id=o.id;
                f.species=o.species==SpeciesId::Tetra ? Species::NeonTetra :
                    o.species==SpeciesId::Guppy ? Species::Guppy : Species::Clownfish;
                f.state=fishBehavior(o.behavior);
                f.position=pos; f.velocity=velocity*side; f.hunger=o.hunger; f.stateTimer=o.behaviorSeconds;
                break;
            }
            case SpeciesId::Moon: {
                // A mild continuous shape change fills the intervals between baked frames.
                const float breath=s.profile==Profile::Desktop ? 1.F-.027F*std::cos(6.2831853F*(phase-.14F)):1.F;
                animals_[animalCount_++]={HabitatSpecies::MoonJellyfish,HabitatBehavior::Drift,pos,phase,
                    (.19F+.063F*((o.id-1)%3))*breath,false};
                break;
            }
            case SpeciesId::BlueDream: case SpeciesId::RiverSnail: {
                const bool shrimp=o.species==SpeciesId::BlueDream;
                const auto behavior=o.behavior==Behavior::Startled ? HabitatBehavior::TailFlick :
                    o.behavior==Behavior::Rest || o.behavior==Behavior::Shelter ? HabitatBehavior::Rest :
                    o.behavior==Behavior::Forage ? HabitatBehavior::Forage : HabitatBehavior::Crawl;
                animals_[animalCount_++]={shrimp?HabitatSpecies::BlueDream:HabitatSpecies::RiverSnail,
                    behavior,pos,phase,shrimp?.196F:.105F,velocity.x>0};
                break;
            }
        }
    }
    for (unsigned f=0;f<s.resources.feed.size();++f) {
        const auto& pool=s.resources.feed[f];
        const unsigned count=static_cast<unsigned>(pool.amount*18);
        for (unsigned i=0;i<count;++i) {
            const float dx=static_cast<float>((i*13)%19)-9.F;
            const float dy=static_cast<float>((i*37)%11)-5.F;
            food_[foodCount_++]={pool.center*side+Vec2{dx,dy},f==1};
        }
    }
}
} // namespace cyberfish::eco
