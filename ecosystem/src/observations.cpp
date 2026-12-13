#include "cyberfish/ecosystem_observations.hpp"
#include <limits>

namespace cyberfish::eco {
namespace {
float foodStock(const EcosystemState& s) noexcept {
    return s.resources.feed[0].amount+s.resources.feed[1].amount;
}
}
EcologyReadout readEcology(const EcosystemState& s) noexcept {
    const auto& r=s.resources;
    EcologyReadout out{s.environment.oxygen,s.environment.clarity,r.feed[0].amount,
                       r.feed[1].amount,r.biofilm,r.debris,r.nutrients,0,s.size?1.F:0.F,0,0,s.size};
    unsigned active=0;
    for (unsigned i=0;i<s.size;++i) {
        const auto& animal=s.organisms[i];
        out.meanEnergy+=animal.energy;
        out.minEnergy=std::min(out.minEnergy,animal.energy);
        out.foraging+=animal.behavior==Behavior::Forage;
        active+=animal.behavior!=Behavior::Rest && animal.behavior!=Behavior::Shelter;
    }
    if (s.size) {
        out.meanEnergy/=s.size;
        out.activity=static_cast<float>(active)/s.size;
    }
    return out;
}
void Monitor::start(const EcosystemState& s) noexcept {
    const auto reading=readEcology(s);
    oxygen_=reading.oxygen; food_=foodStock(s); energy_=reading.meanEnergy; feeding_=reading.foraging;
    lowOxygen_=oxygen_<oxygenEnter; lowFood_=food_<.025F; lowEnergy_=energy_<.36F;
    lastSample_=lastFeedSummary_=s.tick;
    trends_.push({s.tick,reading});
}
void Monitor::append(EcologyEvent event) noexcept {
    if (ordinal_==std::numeric_limits<std::uint64_t>::max()) return;
    event.ordinal=ordinal_+1;
    acceptArchived(event);
}
void Monitor::acceptArchived(const EcologyEvent& event) noexcept {
    if (event.ordinal<=ordinal_) return;
    ordinal_=event.ordinal;
    if (event.source==EventSource::User) manual_.push(event);
    else automatic_.push(event);
}
EcologyEvent Monitor::recent(std::size_t rank) const noexcept {
    std::size_t a=0,b=0;
    while (a+b<events()) {
        const bool manual=b==automatic_.size() ||
            (a<manual_.size() && manual_.recent(a).ordinal>automatic_.recent(b).ordinal);
        const auto& event=manual ? manual_.recent(a++):automatic_.recent(b++);
        if (a+b==rank+1) return event;
    }
    return {};
}
void Monitor::mark(EventKind k,EventSource source,std::uint64_t tick,std::uint8_t detail) noexcept {
    append({tick,0,k,source,detail,0,{}});
}
void Monitor::command(InteractionCommand c,const ControlResult& r,std::uint64_t tick) noexcept {
    if (!r) {
        mark(EventKind::Rejected,EventSource::User,tick,static_cast<std::uint8_t>(r.error));
        return;
    }
    append({r.record.tick,0,EventKind::Command,EventSource::User,static_cast<std::uint8_t>(c.kind),
            static_cast<std::uint8_t>((r.limited?1U:0U)|(c.food==FoodType::Plankton?2U:0U)),
            {r.before,r.after,r.beforeSecondary,r.afterSecondary,c.value}});
}
void Monitor::threshold(float value,float& previous,bool& low,float enter,float recover,
                        EventKind entered,EventKind restored,std::uint64_t tick) noexcept {
    const bool now=low ? value<recover:value<enter;
    if (now!=low) append({tick,0,now?entered:restored,EventSource::Model,0,0,{previous,value}});
    previous=value; low=now;
}
void Monitor::flush(std::uint64_t tick) noexcept {
    lastFeedSummary_=tick;
    if (eaten_>=.00001F) append({tick,0,EventKind::Consumption,EventSource::Model,0,0,{0,eaten_}});
    if (water_>=.00001F) append({tick,0,EventKind::WaterExchanged,EventSource::Model,0,0,{0,water_}});
    eaten_=water_=0;
}
void Monitor::observe(const EcosystemState& s,const ResourceLedger* ledger) noexcept {
    threshold(s.environment.oxygen,oxygen_,lowOxygen_,oxygenEnter,oxygenExit,
              EventKind::OxygenLow,EventKind::OxygenRecovered,s.tick);
    threshold(foodStock(s),food_,lowFood_,.025F,.06F,EventKind::FoodLow,EventKind::FoodRecovered,s.tick);
    if (ledger) {
        constexpr auto outside=static_cast<unsigned>(ResourcePool::Outside);
        for (unsigned i=0;i<3;++i)
            eaten_+=static_cast<float>(std::max(0.,ledger->transfers[i][outside]-ledger->maintenanceOut[i]));
        water_+=static_cast<float>(ledger->maintenanceOut[static_cast<unsigned>(ResourcePool::Debris)]);
    }
    if (s.tick-lastFeedSummary_>=5*ticksPerSecond) flush(s.tick);
    if (s.tick-lastSample_<ticksPerSecond) return;
    lastSample_=s.tick;
    const auto reading=readEcology(s);
    trends_.push({s.tick,reading});
    threshold(reading.meanEnergy,energy_,lowEnergy_,.36F,.48F,EventKind::EnergyLow,EventKind::EnergyRecovered,s.tick);
    const auto current=reading.foraging;
    if (feeding_!=current)
        append({s.tick,0,EventKind::ForagingChanged,EventSource::Model,0,0,
                {static_cast<float>(feeding_),static_cast<float>(current)}});
    feeding_=current;
}
const char* eventSource(EventSource source) noexcept {
    switch (source) {
        case EventSource::User: return "User";
        case EventSource::Model: return "Model";
        case EventSource::Storage: return "Storage";
    }
    return "?";
}
const char* eventTitle(const EcologyEvent& e) noexcept {
    if (e.kind==EventKind::Command) {
        switch (static_cast<CommandKind>(e.detail)) {
            case CommandKind::Feed:
                if (e.values[1]<=e.values[0]) return "Feed request at capacity";
                return e.flags&2 ? "Plankton added":"Pellets added";
            case CommandKind::Light: return "Light setting";
            case CommandKind::Flow: return "Current target";
            case CommandKind::WaterChange: return "Water change queued";
            case CommandKind::Pause: return e.values[1]>0 ? "Paused":"Resumed";
            case CommandKind::Speed: return "Simulation speed";
            case CommandKind::FeedPreference: return "Feeding preference";
        }
    }
    switch (e.kind) {
        case EventKind::Rejected: return "Command rejected";
        case EventKind::Switched: return "Habitat selected";
        case EventKind::Saved: return "World saved";
        case EventKind::Restored: return e.detail ? "Backup recovered":"World restored";
        case EventKind::SaveFailed: return "Save failed";
        case EventKind::OxygenLow: return "Low oxygen threshold";
        case EventKind::OxygenRecovered: return "Oxygen recovered";
        case EventKind::FoodLow: return "Suspended food low";
        case EventKind::FoodRecovered: return "Suspended food recovered";
        case EventKind::EnergyLow: return "Low group energy";
        case EventKind::EnergyRecovered: return "Group energy recovered";
        case EventKind::ForagingChanged: return "Foraging count changed";
        case EventKind::Consumption: return "Food metabolized";
        case EventKind::WaterExchanged: return "Debris removed by water change";
        default: return "Ecology event";
    }
}
}
