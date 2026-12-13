#include "cyberfish/ecosystem_save.hpp"
#ifdef _WIN32
#include "local_store.hpp"
#include <chrono>
#include <fstream>
#endif
#include <algorithm>
#include <cstdlib>
#include <iostream>

using namespace cyberfish::eco;

void check(bool value,const char* message) {
    if (!value) { std::cerr << "FAIL: " << message << '\n'; std::exit(1); }
}
struct MemoryCard : SlotMedia {
    std::array<SaveBytes,2> slots;
    bool cutWrite{};
    SaveError read(unsigned slot,SaveBytes& dest) noexcept override {
        dest=slots[slot];
        return dest.size ? SaveError::None : SaveError::Missing;
    }
    SaveError write(unsigned slot,cyberfish::ArrayView<const std::uint8_t> bytes) noexcept override {
        auto& dest=slots[slot];
        dest.size=cutWrite ? bytes.size()/2 : bytes.size();
        std::copy_n(bytes.begin(),dest.size,dest.bytes.begin());
        return cutWrite ? SaveError::Io : SaveError::None;
    }
};

void checksum(SaveBytes& data) {
    std::uint32_t crc=0xffffffff;
    for (std::size_t i=0;i<data.size-4;++i) {
        crc^=data.bytes[i];
        for (int b=0;b<8;++b) crc=(crc>>1)^((crc&1) ? 0xedb88320u : 0u);
    }
    for (int i=0;i<4;++i) data.bytes[data.size-4+i]=static_cast<std::uint8_t>((~crc)>>(i*8));
}

int main() {
    Ecosystem original(HabitatType::Freshwater);
    check(original.apply({CommandKind::Feed,FoodType::Pellets,{.4F,.2F},.55F}),"feed before save");
    check(original.apply({CommandKind::FeedPreference,FoodType::Plankton,{},.36F}),"save feed preset");
    for (unsigned i=0;i<260;++i) original.advance(.05);
    auto state=original.snapshot().state();
    state.lastSavedAt=1796256000;
    SaveBytes record;
    check(encode({state,1},record)==SaveError::None,"encode");
    SavedWorld result;
    check(decode(record.view(),result)==SaveError::None,"round trip");
    check(result.state.tick==260 && result.state.seed==state.seed && result.state.rng==state.rng &&
          result.state.lastSavedAt==state.lastSavedAt && result.state.lastCommand.sequence==2 &&
          result.state.settings.food==FoodType::Plankton && result.state.settings.amount==.36F,"preserved state");
    SaveBytes same;
    check(encode(result,same)==SaveError::None && same.size==record.size &&
          std::equal(same.view().begin(),same.view().end(),record.view().begin()),"byte exact round trip");
    Ecosystem continuation(HabitatType::Freshwater,Profile::Desktop,3);
    check(continuation.restore(result.state)==StateError::None,"restore");
    for (int i=0;i<80;++i) { original.advance(.05); continuation.advance(.05); }
    check(original.snapshot().state().organisms[0].position.y==continuation.snapshot().state().organisms[0].position.y,
          "resumed deterministic position");

    auto altered=record;
    altered.bytes[20]^=0x80;
    check(decode(altered.view(),result)==SaveError::Corrupt,"CRC detects corruption");
    altered=record;
    altered.bytes[4]=0;
    checksum(altered);
    check(decode(altered.view(),result)==SaveError::UnsupportedVersion,"old version explicitly rejected");
    auto unavailable=state;
    unavailable.organisms[0].artRevision=99;
    check(encode({unavailable,1},same)==SaveError::MissingResource,"missing asset rejects save");
    // Header + generation/identity + environment/resources + settings + command + ID/species.
    const std::size_t firstArt=8+8+8+2+8+8+8+8+28+24+12+30+34+1+4+1;
    auto unknownArt=record;
    unknownArt.bytes[firstArt]=99;
    checksum(unknownArt);
    check(decode(unknownArt.view(),result)==SaveError::MissingResource,"missing resource in valid-CRC input");
    for (std::size_t n=0;n<record.size;++n)
        check(decode({record.bytes.data(),n},result)!=SaveError::None,"reject truncated record");
    MemoryCard media;
    check(readNewest(media,result)==SaveError::Missing,"empty slots");
    check(writeNext(media,state)==SaveError::None,"first slot");
    state.tick+=1;
    check(writeNext(media,state)==SaveError::None,"second slot");
    check(readNewest(media,result)==SaveError::None && result.generation==2,"prefer newest slot");
    media.cutWrite=true;
    check(writeNext(media,state)==SaveError::Io,"interrupted slot write");
    check(readNewest(media,result)==SaveError::None && result.generation==2,"recover newest intact slot");

#ifdef _WIN32
    const auto key=std::chrono::steady_clock::now().time_since_epoch().count();
    const auto directory=std::filesystem::path("save-tests")/std::to_string(key);
    const auto path=directory/"freshwater.cfs";
    {
        LocalStore local(path,HabitatType::Freshwater);
        check(local.load(result).status==SaveError::Missing,"no local save");
        check(local.save(state)==SaveError::None,"first file");
        LocalStore locked(path,HabitatType::Freshwater);
        check(locked.save(state)==SaveError::Io,"concurrent writer locked out");
        state.tick+=1;
        check(local.save(state)==SaveError::None,"main and previous");
    }
    {
        LocalStore local(path,HabitatType::Freshwater);
        check(local.load(result).status==SaveError::None && result.state.tick==state.tick,"new session resumes");
        std::ofstream(path,std::ios::binary|std::ios::trunc) << "damage";
        const auto recovered=local.load(result);
        check(recovered.status==SaveError::None && recovered.recovered && recovered.primaryIssue==SaveError::Corrupt &&
              result.state.tick==state.tick-1,"backup recovered");
        check(local.save(state)==SaveError::None,"restoring keeps previous good file");
        std::ofstream future(path,std::ios::binary|std::ios::trunc);
        future.write(reinterpret_cast<const char*>(altered.bytes.data()),altered.size);
        future.close();
        check(local.load(result).primaryIssue==SaveError::UnsupportedVersion,"unsupported version surfaced");
        check(local.save(state)==SaveError::UnsupportedVersion,"unsupported version retained");
    }
#endif
    std::cout << "PASS: codec, validation, recent backup and interrupted slot; freshwater="<<record.size<<" bytes\n";
}
