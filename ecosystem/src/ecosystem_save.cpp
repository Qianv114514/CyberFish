#include "cyberfish/ecosystem_save.hpp"
#include <cstring>
#include <limits>
#include <type_traits>

namespace cyberfish::eco {
namespace {
constexpr std::uint32_t magic=0x4F434643;  // CFCO
constexpr std::size_t headerBytes=8, trailerBytes=4;
static_assert(sizeof(float)==4 && std::numeric_limits<float>::is_iec559);

class Writer {
public:
    explicit Writer(SaveBytes& output) : out_(output) {}
    template<class T> void put(T& value) noexcept {
        if constexpr (std::is_enum_v<T>) {
            auto bits=static_cast<std::underlying_type_t<T>>(value);
            put(bits);
        } else if constexpr (std::is_same_v<T,float>) {
            std::uint32_t bits;
            std::memcpy(&bits,&value,4);
            put(bits);
        } else {
            if (at+sizeof(T)>out_.bytes.size()) { ok=false; return; }
            auto bits=static_cast<std::uint64_t>(value);
            for (unsigned i=0;i<sizeof(T);++i) out_.bytes[at++]=static_cast<std::uint8_t>(bits>>(8*i));
        }
    }
    std::size_t at{};
    bool ok{true};
private:
    SaveBytes& out_;
};
class Reader {
public:
    explicit Reader(ArrayView<const std::uint8_t> input) : in_(input) {}
    template<class T> void put(T& value) noexcept {
        if constexpr (std::is_enum_v<T>) {
            std::underlying_type_t<T> bits{};
            put(bits);
            value=static_cast<T>(bits);
        } else if constexpr (std::is_same_v<T,float>) {
            std::uint32_t bits{};
            put(bits);
            std::memcpy(&value,&bits,4);
        } else {
            if (at+sizeof(T)>in_.size()) { ok=false; return; }
            std::uint64_t bits=0;
            for (unsigned i=0;i<sizeof(T);++i) bits|=std::uint64_t{in_[at++]}<<(8*i);
            value=static_cast<T>(bits);
        }
    }
    std::size_t at{};
    bool ok{true};
private:
    ArrayView<const std::uint8_t> in_;
};

template<class Codec> void fields(Codec& io,SavedWorld& record) noexcept {
    auto vec=[&](Vec2& v) { io.put(v.x); io.put(v.y); };
    auto& s=record.state;
    io.put(record.generation);
    io.put(s.worldId); io.put(s.habitat); io.put(s.profile); io.put(s.tick);
    io.put(s.seed); io.put(s.rng); io.put(s.lastSavedAt);
    auto& e=s.environment;
    io.put(e.phase); io.put(e.light); vec(e.flow); io.put(e.clarity); io.put(e.oxygen); io.put(e.temperature);
    for (auto& f:s.resources.feed) { io.put(f.amount); vec(f.center); }
    io.put(s.resources.biofilm); io.put(s.resources.debris); io.put(s.resources.nutrients);
    auto& prefs=s.settings;
    io.put(prefs.lightLevel); io.put(prefs.targetPhase); vec(prefs.targetFlow);
    io.put(prefs.pendingWaterChange); io.put(prefs.speed);
    std::uint8_t paused=prefs.paused;
    io.put(paused);
    if (paused>1) io.ok=false;
    prefs.paused=paused!=0;
    io.put(prefs.food); io.put(prefs.amount);
    auto& last=s.lastCommand;
    io.put(last.sequence); io.put(last.tick); io.put(last.command.kind); io.put(last.command.food);
    vec(last.command.point); io.put(last.command.value); io.put(last.command.phase);
    io.put(s.size);
    if (s.size>maxOrganisms) { io.ok=false; return; }
    for (unsigned i=0;i<s.size;++i) {
        auto& o=s.organisms[i];
        io.put(o.id); io.put(o.species); io.put(o.artRevision); io.put(o.behavior);
        vec(o.position); vec(o.velocity); io.put(o.energy); io.put(o.hunger); io.put(o.health);
        io.put(o.behaviorSeconds); io.put(o.phase); io.put(o.group);
    }
}

std::uint32_t crc(ArrayView<const std::uint8_t> data) noexcept {
    std::uint32_t hash=0xffffffffu;
    for (auto b:data) {
        hash^=b;
        for (unsigned i=0;i<8;++i) hash=(hash>>1)^((hash&1u) ? 0xedb88320u : 0u);
    }
    return ~hash;
}
SaveError stateStatus(const EcosystemState& state) noexcept {
    switch (validate(state)) {
        case StateError::None: return SaveError::None;
        case StateError::MissingResource: return SaveError::MissingResource;
        default: return SaveError::InvalidState;
    }
}
SaveError readSlot(SlotMedia& media,unsigned index,SavedWorld& value) noexcept {
    SaveBytes bytes;
    const auto result=media.read(index,bytes);
    if (result!=SaveError::None) return result;
    if (bytes.size>bytes.bytes.size()) return SaveError::Corrupt;
    return decode(bytes.view(),value);
}
struct Slots {
    std::array<SavedWorld,2> values;
    std::array<SaveError,2> status;
    explicit Slots(SlotMedia& media)
        : status{{readSlot(media,0,values[0]),readSlot(media,1,values[1])}} {}
    int newest() const noexcept {
        if (status[0]!=SaveError::None) return status[1]==SaveError::None ? 1 : -1;
        if (status[1]==SaveError::None && values[1].generation>values[0].generation) return 1;
        return 0;
    }
};
}

SaveError encode(const SavedWorld& record,SaveBytes& bytes) noexcept {
    bytes.size=0;
    if (!record.generation) return SaveError::InvalidState;
    const auto valid=stateStatus(record.state);
    if (valid!=SaveError::None) return valid;
    SavedWorld copy=record;
    Writer writer(bytes);
    writer.at=headerBytes;
    fields(writer,copy);
    if (!writer.ok || writer.at+trailerBytes>bytes.bytes.size()) return SaveError::InvalidState;
    const auto payloadEnd=writer.at;
    auto type=magic;
    auto version=schemaVersion;
    auto length=static_cast<std::uint16_t>(payloadEnd-headerBytes);
    writer.at=0;
    writer.put(type); writer.put(version); writer.put(length);
    auto check=crc({bytes.bytes.data(),payloadEnd});
    writer.at=payloadEnd;
    writer.put(check);
    bytes.size=writer.at;
    return SaveError::None;
}
SaveError decode(ArrayView<const std::uint8_t> bytes,SavedWorld& record) noexcept {
    if (bytes.size()<headerBytes+trailerBytes || bytes.size()>SaveBytes{}.bytes.size()) return SaveError::Corrupt;
    Reader header(bytes);
    std::uint32_t type{},stored{};
    std::uint16_t version{},length{};
    header.put(type); header.put(version); header.put(length);
    if (type!=magic || length+headerBytes+trailerBytes!=bytes.size()) return SaveError::Corrupt;
    const auto payloadEnd=bytes.size()-trailerBytes;
    header.at=payloadEnd;
    header.put(stored);
    if (crc({bytes.begin(),payloadEnd})!=stored) return SaveError::Corrupt;
    if (version!=schemaVersion) return SaveError::UnsupportedVersion;
    Reader reader({bytes.begin(),payloadEnd});
    reader.at=headerBytes;
    SavedWorld candidate;
    fields(reader,candidate);
    if (!reader.ok || reader.at!=payloadEnd || !candidate.generation) return SaveError::Corrupt;
    const auto status=stateStatus(candidate.state);
    if (status==SaveError::None) record=candidate;
    return status;
}
SaveError readNewest(SlotMedia& media,SavedWorld& record) noexcept {
    const Slots slots(media);
    const auto index=slots.newest();
    if (index>=0) {
        record=slots.values[static_cast<unsigned>(index)];
        return SaveError::None;
    }
    for (auto error:slots.status) if (error==SaveError::UnsupportedVersion) return error;
    for (auto error:slots.status) if (error!=SaveError::Missing) return error;
    return SaveError::Missing;
}
SaveError writeNext(SlotMedia& media,const EcosystemState& state) noexcept {
    const Slots slots(media);
    for (auto status:slots.status)
        if (status==SaveError::UnsupportedVersion || status==SaveError::Io) return status;
    const int best=slots.newest();
    const auto generation=best<0 ? 0 : slots.values[static_cast<unsigned>(best)].generation;
    if (generation==std::numeric_limits<std::uint64_t>::max()) return SaveError::InvalidState;
    const unsigned target=best==0 ? 1 : 0;
    SaveBytes data;
    const auto result=encode({state,generation+1},data);
    if (result!=SaveError::None) return result;
    const auto written=media.write(target,data.view());
    if (written!=SaveError::None) return written;
    SavedWorld reread;
    const auto verified=readSlot(media,target,reread);
    return verified==SaveError::None && reread.generation!=generation+1 ? SaveError::Corrupt : verified;
}
const char* describe(SaveError error) noexcept {
    switch (error) {
        case SaveError::None: return "OK";
        case SaveError::Missing: return "No save";
        case SaveError::Io: return "Storage I/O error or lock busy";
        case SaveError::Corrupt: return "Save integrity check failed";
        case SaveError::UnsupportedVersion: return "Unsupported save version";
        case SaveError::InvalidState: return "Invalid ecosystem state";
        case SaveError::MissingResource: return "Missing visual resource revision";
    }
    return "Unknown save error";
}
} // namespace cyberfish::eco
