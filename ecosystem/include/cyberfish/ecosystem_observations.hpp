#pragma once
#include "cyberfish/ecosystem_controls.hpp"

namespace cyberfish::eco {
enum class EventKind : std::uint8_t {
    Command, Rejected, Switched, Saved, Restored, SaveFailed, OxygenLow, OxygenRecovered,
    FoodLow, FoodRecovered, EnergyLow, EnergyRecovered, ForagingChanged, Consumption, WaterExchanged
};
enum class EventSource : std::uint8_t { User, Model, Storage };
struct EcologyEvent {
    std::uint64_t tick{},ordinal{};
    EventKind kind{};
    EventSource source{};
    std::uint8_t detail{},flags{};
    std::array<float,5> values{};
};
struct EcologyReadout {
    float oxygen{},clarity{},pellets{},plankton{},biofilm{},debris{},nutrients{};
    float meanEnergy{},minEnergy{},activity{};
    std::uint8_t foraging{},population{};
};
struct TrendPoint { std::uint64_t tick{}; EcologyReadout reading{}; };
[[nodiscard]] EcologyReadout readEcology(const EcosystemState& state) noexcept;

template<class T,std::size_t Capacity> class RecentHistory {
public:
    void push(const T& value) noexcept {
        entries_[next_]=value;
        next_=(next_+1)%Capacity;
        size_=std::min(size_+1,Capacity);
    }
    [[nodiscard]] const T& recent(std::size_t rank) const noexcept {
        return entries_[(next_+Capacity-1-rank)%Capacity];
    }
    [[nodiscard]] std::size_t size() const noexcept { return size_; }
private:
    std::array<T,Capacity> entries_{};
    std::size_t next_{},size_{};
};

class Monitor {
public:
    static constexpr std::size_t manualCapacity=32,modelCapacity=32,trendCapacity=90;
    static constexpr float oxygenEnter=.38F,oxygenExit=.46F;
    void start(const EcosystemState& state) noexcept;
    void command(InteractionCommand c,const ControlResult& result,std::uint64_t tick) noexcept;
    void observe(const EcosystemState& state,const ResourceLedger* ledger=nullptr) noexcept;
    void mark(EventKind kind,EventSource source,std::uint64_t tick,std::uint8_t detail=0) noexcept;
    void flush(std::uint64_t tick) noexcept;
    void acceptArchived(const EcologyEvent& event) noexcept;
    [[nodiscard]] std::uint8_t alertFlags() const noexcept {
        return static_cast<std::uint8_t>(lowOxygen_+2*lowFood_+4*lowEnergy_);
    }
    void restoreAlertFlags(std::uint8_t bits) noexcept {
        lowOxygen_=bits&1; lowFood_=bits&2; lowEnergy_=bits&4;
    }
    [[nodiscard]] EcologyEvent recent(std::size_t rank) const noexcept;
    [[nodiscard]] std::size_t events() const noexcept { return manual_.size()+automatic_.size(); }
    [[nodiscard]] std::size_t trends() const noexcept { return trends_.size(); }
    [[nodiscard]] const TrendPoint& trend(std::size_t rank) const noexcept { return trends_.recent(rank); }
private:
    void append(EcologyEvent event) noexcept;
    void threshold(float value,float& previous,bool& low,float enter,float recover,
                   EventKind entered,EventKind restored,std::uint64_t tick) noexcept;
    RecentHistory<EcologyEvent,manualCapacity> manual_;
    RecentHistory<EcologyEvent,modelCapacity> automatic_;
    RecentHistory<TrendPoint,trendCapacity> trends_;
    std::uint64_t ordinal_{},lastSample_{},lastFeedSummary_{};
    float oxygen_{},food_{},energy_{},eaten_{},water_{};
    unsigned feeding_{};
    bool lowOxygen_{},lowFood_{},lowEnergy_{};
};
[[nodiscard]] const char* eventTitle(const EcologyEvent& event) noexcept;
[[nodiscard]] const char* eventSource(EventSource source) noexcept;
}
