#include "ui_preference_store.hpp"
#include <fstream>
#include <windows.h>
#include <string>

namespace cyberfish::eco {
std::uint32_t uiPreferenceCrc(const std::uint8_t* data,std::size_t size) noexcept {
    std::uint32_t crc=0xffffffffU;
    for(std::size_t i=0;i<size;++i){crc^=data[i];for(unsigned b=0;b<8;++b)crc=(crc>>1)^(0xedb88320U&-(crc&1U));}
    return ~crc;
}
UiPreferenceRecord encodeUiPreferences(UiPreferences value) noexcept {
    UiPreferenceRecord out{'C','F','U','I',1,4,value.mode,value.visual,value.quality,
                           static_cast<std::uint8_t>(value.hud),0,0,0,0};
    const auto crc=uiPreferenceCrc(out.data(),10);
    for(unsigned i=0;i<4;++i)out[10+i]=static_cast<std::uint8_t>(crc>>(8*i));
    return out;
}
bool decodeUiPreferences(const UiPreferenceRecord& bytes,UiPreferences& value) noexcept {
    if(bytes[0]!='C'||bytes[1]!='F'||bytes[2]!='U'||bytes[3]!='I'||bytes[4]!=1||bytes[5]!=4)return false;
    const auto stored=std::uint32_t(bytes[10])|(std::uint32_t(bytes[11])<<8)|
        (std::uint32_t(bytes[12])<<16)|(std::uint32_t(bytes[13])<<24);
    if(stored!=uiPreferenceCrc(bytes.data(),10)||bytes[6]>1||bytes[7]>3||bytes[8]>2||bytes[9]>1)return false;
    value={bytes[6],bytes[7],bytes[8],bytes[9]!=0};
    return true;
}
UiPreferenceResult UiPreferenceStore::load(UiPreferences& value) const noexcept {
    try {
        std::ifstream in(path_,std::ios::binary);
        if(!in)return std::filesystem::exists(path_)?UiPreferenceResult::IoError:UiPreferenceResult::Missing;
        UiPreferenceRecord bytes{}; in.read(reinterpret_cast<char*>(bytes.data()),bytes.size());
        char extra{}; if(!in||in.get(extra))return UiPreferenceResult::Invalid;
        return decodeUiPreferences(bytes,value)?UiPreferenceResult::Loaded:UiPreferenceResult::Invalid;
    } catch(...) { return UiPreferenceResult::IoError; }
}
UiPreferenceResult UiPreferenceStore::save(UiPreferences value) const noexcept {
    if(value.mode>1||value.visual>3||value.quality>2)return UiPreferenceResult::Invalid;
    try {
        if(!path_.parent_path().empty())std::filesystem::create_directories(path_.parent_path());
        auto temp=path_; temp+=L".tmp."+std::to_wstring(GetCurrentProcessId());
        const auto bytes=encodeUiPreferences(value);
        {std::ofstream out(temp,std::ios::binary|std::ios::trunc);if(!out)return UiPreferenceResult::IoError;
         out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());out.flush();if(!out)return UiPreferenceResult::IoError;}
        if(!MoveFileExW(temp.c_str(),path_.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) {
            DeleteFileW(temp.c_str()); return UiPreferenceResult::IoError;
        }
        return UiPreferenceResult::Loaded;
    } catch(...) { return UiPreferenceResult::IoError; }
}
} // namespace cyberfish::eco
