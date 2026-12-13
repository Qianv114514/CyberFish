#include "local_store.hpp"
#include <algorithm>
#include <limits>
#include <type_traits>
#include <utility>

namespace cyberfish::eco {
namespace {
template<class Bytes> SaveError read(const std::filesystem::path& path,Bytes& bytes) {
    const auto handle=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    if (handle==INVALID_HANDLE_VALUE) {
        const auto error=GetLastError();
        return error==ERROR_FILE_NOT_FOUND || error==ERROR_PATH_NOT_FOUND ? SaveError::Missing:SaveError::Io;
    }
    LARGE_INTEGER size{};
    DWORD n{};
    const bool sized=GetFileSizeEx(handle,&size);
    const bool bounded=sized && size.QuadPart>0 && size.QuadPart<=static_cast<LONGLONG>(bytes.bytes.size());
    const bool opened=bounded && ReadFile(handle,bytes.bytes.data(),static_cast<DWORD>(size.QuadPart),&n,nullptr);
    CloseHandle(handle);
    if (!sized || (bounded && !opened)) return SaveError::Io;
    if (!bounded || n!=size.QuadPart) return SaveError::Corrupt;
    bytes.size=n;
    return SaveError::None;
}
SaveError loadFile(const std::filesystem::path& path,SaveBytes& bytes,SavedWorld& data,HabitatType habitat) {
    auto error=read(path,bytes);
    if (error==SaveError::None) error=decode(bytes.view(),data);
    if (error==SaveError::None && data.state.habitat!=habitat) return SaveError::InvalidState;
    return error;
}
template<class Bytes> SaveError replace(const std::filesystem::path& path,const Bytes& source) {
    auto temp=path;
    temp+=L".tmp";
    const HANDLE handle=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (handle==INVALID_HANDLE_VALUE) return SaveError::Io;
    DWORD n{};
    const bool flushed=WriteFile(handle,source.bytes.data(),static_cast<DWORD>(source.size),&n,nullptr) &&
        n==source.size && FlushFileBuffers(handle);
    CloseHandle(handle);
    if (!flushed) return SaveError::Io;
    Bytes actual;
    const auto loaded=read(temp,actual);
    if (loaded!=SaveError::None) return loaded;
    if (actual.size!=source.size || !std::equal(actual.bytes.begin(),actual.bytes.begin()+actual.size,source.bytes.begin()))
        return SaveError::Corrupt;
    if constexpr (std::is_same_v<Bytes,SaveBytes>) {
        SavedWorld verified;
        const auto status=decode(actual.view(),verified);
        if (status!=SaveError::None) return status;
    }
    return MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH) ?
        SaveError::None:SaveError::Io;
}
bool blocksWrite(SaveError e) {
    return e==SaveError::UnsupportedVersion || e==SaveError::Io || e==SaveError::MissingResource;
}
}

LocalStore::LocalStore(std::filesystem::path path,HabitatType habitat)
    : primary_(std::move(path)),backup_(primary_),habitat_(habitat) {
    backup_+=L".bak";
    std::error_code ec;
    if (primary_.has_parent_path()) std::filesystem::create_directories(primary_.parent_path(),ec);
    if (ec) return;
    auto lock=primary_;
    lock+=L".lock";
    lock_=CreateFileW(lock.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
}
LocalStore::~LocalStore() {
    if (lock_!=INVALID_HANDLE_VALUE) CloseHandle(lock_);
}
LoadOutcome LocalStore::load(SavedWorld& record) const {
    if (lock_==INVALID_HANDLE_VALUE) return {SaveError::Io,SaveError::Io,false};
    SaveBytes data;
    const auto primary=loadFile(primary_,data,record,habitat_);
    if (primary==SaveError::None) return {primary,primary,false};
    const auto backup=loadFile(backup_,data,record,habitat_);
    if (backup==SaveError::None) return {backup,primary,true};
    return {primary==SaveError::Missing ? backup:primary,primary,false};
}
SaveError LocalStore::save(const EcosystemState& state,std::uint64_t* written) const {
    if (lock_==INVALID_HANDLE_VALUE) return SaveError::Io;
    if (state.habitat!=habitat_) return SaveError::InvalidState;
    SavedWorld primary,backup;
    SaveBytes original,prior,updated;
    const auto a=loadFile(primary_,original,primary,habitat_);
    const auto b=loadFile(backup_,prior,backup,habitat_);
    if (blocksWrite(a)) return a;
    if (blocksWrite(b)) return b;
    if (a!=SaveError::None && b!=SaveError::None && (a!=SaveError::Missing || b!=SaveError::Missing))
        return a==SaveError::Missing ? b:a;
    const auto generation=std::max(a==SaveError::None ? primary.generation:0,
                                   b==SaveError::None ? backup.generation:0);
    if (generation==std::numeric_limits<std::uint64_t>::max()) return SaveError::InvalidState;
    auto result=encode({state,generation+1},updated);
    if (result!=SaveError::None) return result;
    if (a==SaveError::None && (b!=SaveError::None || primary.generation>=backup.generation)) {
        result=replace(backup_,original);
        if (result!=SaveError::None) return result;
    }
    result=replace(primary_,updated);
    if (result==SaveError::None && written) *written=generation+1;
    return result;
}
std::filesystem::path LocalStore::observationsPath(std::uint64_t generation) const {
    auto path=primary_;
    path+=generation%2 ? L".events.1":L".events.0";
    return path;
}
SaveError LocalStore::loadObservations(const SavedWorld& core,Monitor& monitor,std::uint8_t& page) const {
    if (lock_==INVALID_HANDLE_VALUE) return SaveError::Io;
    ObservationBytes bytes;
    const auto status=read(observationsPath(core.generation),bytes);
    return status==SaveError::None ? decodeObservations(core,bytes,monitor,page):status;
}
SaveError LocalStore::saveObservations(const SavedWorld& core,const Monitor& monitor,std::uint8_t page) const {
    if (lock_==INVALID_HANDLE_VALUE) return SaveError::Io;
    const auto path=observationsPath(core.generation);
    ObservationBytes bytes;
    const auto status=encodeObservations(core,monitor,page,bytes);
    if (status!=SaveError::None) return status;
    // An unfamiliar format is left intact for the version that created it.
    ObservationBytes existing;
    const auto present=read(path,existing);
    if (present==SaveError::Io) return present;
    if (present==SaveError::None && existing.size>=6 &&
        existing.bytes[0]=='C' && existing.bytes[1]=='F' && existing.bytes[2]=='E' && existing.bytes[3]=='V' &&
        (existing.bytes[4]!=1 || existing.bytes[5]!=0)) return SaveError::UnsupportedVersion;
    return replace(path,bytes);
}
} // namespace cyberfish::eco
