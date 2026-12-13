#include "observation_store.hpp"
#include <cmath>
#include <cstring>
#include <limits>
#include <type_traits>

namespace cyberfish::eco {
namespace {
constexpr std::uint32_t magic=0x56454643; // CFEV
constexpr std::uint16_t version=1;
constexpr auto maxEvents=Monitor::manualCapacity+Monitor::modelCapacity;
std::uint32_t crc(ArrayView<const std::uint8_t> bytes) noexcept {
    std::uint32_t value=~std::uint32_t{};
    for (const auto byte:bytes) {
        value^=byte;
        for (int i=0;i<8;++i) value=(value>>1)^((value&1U) ? 0xedb88320U:0);
    }
    return ~value;
}
template<class T> void put(ObservationBytes& out,T value) noexcept {
    static_assert(std::is_unsigned_v<T>);
    for (unsigned i=0;i<sizeof(T);++i) out.bytes[out.size++]=static_cast<std::uint8_t>(value>>(8*i));
}
class Reader {
public:
    explicit Reader(ArrayView<const std::uint8_t> bytes) noexcept : data_(bytes) {}
    template<class T> T take() noexcept {
        static_assert(std::is_unsigned_v<T>);
        if (at_+sizeof(T)>data_.size()) { good_=false; return 0; }
        std::uint64_t value=0;
        for (unsigned i=0;i<sizeof(T);++i) value|=std::uint64_t(data_[at_++])<<(8*i);
        return static_cast<T>(value);
    }
    bool finished() const noexcept { return good_ && at_==data_.size(); }
private:
    ArrayView<const std::uint8_t> data_;
    std::size_t at_{};
    bool good_{true};
};
std::uint32_t identity(const SavedWorld& saved) noexcept {
    SaveBytes core;
    if (encode(saved,core)!=SaveError::None) return 0;
    Reader tail({core.bytes.data()+core.size-4,4});
    return tail.take<std::uint32_t>();
}
void eventBytes(ObservationBytes& out,const EcologyEvent& e) noexcept {
    put(out,e.tick); put(out,e.ordinal);
    put(out,static_cast<std::uint8_t>(e.kind)); put(out,static_cast<std::uint8_t>(e.source));
    put(out,e.detail); put(out,e.flags);
    for (const auto value:e.values) {
        std::uint32_t bits{};
        std::memcpy(&bits,&value,sizeof(bits));
        put(out,bits);
    }
}
EcologyEvent readEvent(Reader& r) noexcept {
    EcologyEvent out;
    out.tick=r.take<std::uint64_t>(); out.ordinal=r.take<std::uint64_t>();
    out.kind=static_cast<EventKind>(r.take<std::uint8_t>());
    out.source=static_cast<EventSource>(r.take<std::uint8_t>());
    out.detail=r.take<std::uint8_t>(); out.flags=r.take<std::uint8_t>();
    for (auto& value:out.values) {
        const auto bits=r.take<std::uint32_t>();
        std::memcpy(&value,&bits,sizeof(bits));
    }
    return out;
}
bool valid(const EcologyEvent& e) noexcept {
    if (e.kind>EventKind::WaterExchanged || e.source>EventSource::Storage || e.flags>3 ||
        e.ordinal==std::numeric_limits<std::uint64_t>::max()) return false;
    if (e.kind==EventKind::Command && e.detail>static_cast<unsigned>(CommandKind::FeedPreference)) return false;
    if (e.kind==EventKind::Rejected && e.detail>static_cast<unsigned>(ControlError::Sequence)) return false;
    for (float v:e.values) if (!std::isfinite(v)) return false;
    return true;
}
}

SaveError encodeObservations(const SavedWorld& saved,const Monitor& monitor,std::uint8_t page,ObservationBytes& out) noexcept {
    static_assert(40*maxEvents+40<ObservationBytes{}.bytes.size());
    if (page>3 || !saved.generation) return SaveError::InvalidState;
    out.size=0;
    put(out,magic); put(out,version); put(out,saved.generation); put(out,identity(saved));
    put(out,saved.state.worldId); put(out,saved.state.tick);
    put(out,page); put(out,monitor.alertFlags()); put(out,static_cast<std::uint8_t>(monitor.events()));
    for (std::size_t i=monitor.events();i>0;--i) eventBytes(out,monitor.recent(i-1));
    put(out,crc(out.view()));
    return SaveError::None;
}

SaveError decodeObservations(const SavedWorld& saved,const ObservationBytes& in,Monitor& monitor,std::uint8_t& page) noexcept {
    constexpr std::size_t header=37, trailer=4, record=40;
    if (in.size<header+trailer || in.size>in.bytes.size()) return SaveError::Corrupt;
    const auto body=in.size-trailer;
    Reader crcReader({in.bytes.data()+body,trailer});
    if (crcReader.take<std::uint32_t>()!=crc({in.bytes.data(),body})) return SaveError::Corrupt;
    Reader r({in.bytes.data(),body});
    if (r.take<std::uint32_t>()!=magic) return SaveError::Corrupt;
    if (r.take<std::uint16_t>()!=version) return SaveError::UnsupportedVersion;
    const auto generation=r.take<std::uint64_t>();
    const auto signature=r.take<std::uint32_t>();
    const auto worldId=r.take<std::uint64_t>();
    const auto tick=r.take<std::uint64_t>();
    if (generation!=saved.generation || signature!=identity(saved) || worldId!=saved.state.worldId ||
        tick!=saved.state.tick) return SaveError::InvalidState;
    const auto mode=r.take<std::uint8_t>(), flags=r.take<std::uint8_t>(), count=r.take<std::uint8_t>();
    if (mode>3 || flags>7 || count>maxEvents || body!=header+record*count) return SaveError::Corrupt;
    std::array<EcologyEvent,maxEvents> entries{};
    unsigned users=0;
    std::uint64_t last=0,lastTick=0;
    for (unsigned i=0;i<count;++i) {
        auto e=readEvent(r);
        if (!valid(e) || e.ordinal<=last || e.tick<lastTick || e.tick>tick) return SaveError::Corrupt;
        last=e.ordinal; lastTick=e.tick;
        users+=e.source==EventSource::User;
        entries[i]=e;
    }
    if (!r.finished() || users>Monitor::manualCapacity || count-users>Monitor::modelCapacity)
        return SaveError::Corrupt;
    for (unsigned i=0;i<count;++i) monitor.acceptArchived(entries[i]);
    monitor.restoreAlertFlags(flags);
    page=mode;
    return SaveError::None;
}
}
