#include "ui_preference_store.hpp"
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
using namespace cyberfish::eco;
void check(bool v,const char* label){if(!v){std::cerr<<"FAIL: "<<label<<'\n';std::exit(1);}}
int main(){
    UiPreferences input{1,3,2,false},decoded{};
    const auto bytes=encodeUiPreferences(input);
    check(decodeUiPreferences(bytes,decoded)&&decoded==input,"CFUI v1 preference round trip");
    auto corrupt=bytes; corrupt[7]^=0x08;
    check(!decodeUiPreferences(corrupt,decoded),"checksum detects a damaged sidecar");
    auto future=bytes; future[4]=2;
    check(!decodeUiPreferences(future,decoded),"unknown version is rejected safely");
    const auto path=std::filesystem::temp_directory_path()/("plan14-ui-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".cfui");
    UiPreferenceStore store(path);
    check(store.load(decoded)==UiPreferenceResult::Missing,"missing preference starts from defaults");
    check(store.save(input)==UiPreferenceResult::Loaded,"atomic sidecar save succeeds");
    check(store.load(decoded)==UiPreferenceResult::Loaded&&decoded==input,"sidecar survives reload");
    {std::fstream file(path,std::ios::binary|std::ios::in|std::ios::out);file.seekp(7);char byte=0xff;file.write(&byte,1);}
    check(store.load(decoded)==UiPreferenceResult::Invalid,"damaged persisted sidecar falls back cleanly");
    std::filesystem::remove(path);
    std::cout<<"PASS: versioned UI preference encoding and corruption checks\n";
}
