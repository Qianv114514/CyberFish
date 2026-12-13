#define NOMINMAX
#include "Arduino_GFX_Library.h"
#include "living_view.hpp"
#include <windows.h>
#include <gdiplus.h>
#include <iostream>
#include <string>
void setup();
void loop();
namespace cyberfish::tour { void benthos(uint16_t*,int,int); }
namespace t=cyberfish::tour;
void check(bool ok,const char* name){ if(!ok) { std::cerr<<"FAIL "<<name<<'\n'; std::exit(1); } }
void save(const wchar_t* name) {
    static const CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
    Gdiplus::Bitmap img(240,240,PixelFormat24bppRGB);
    for(int y=0;y<240;++y) for(int x=0;x<240;++x){
        auto v=capture[y*240+x];
        img.SetPixel(x,y,Gdiplus::Color((v>>11)*255/31,((v>>5)&63)*255/63,(v&31)*255/31));
    }
    check(img.Save(name,&png,nullptr)==Gdiplus::Ok,"native PNG capture");
}
int main(){
    ULONG_PTR token{};
    Gdiplus::GdiplusStartupInput options;
    check(Gdiplus::GdiplusStartup(&token,&options,nullptr)==Gdiplus::Ok,"GDI+");
    setup(); clockUs=20000;
    unsigned hits=0;
    cyberfish::eco::LivingTank reference;
    for(int i=1;i<=290;++i){
        bands=0; clockUs+=30000; loop(); Serial.output.clear();
        check(bands==20,"240px transfer");
        while(reference.snapshot().state().tick<t::creekReading().tick) reference.step();
        check(reference.cycle().scuds.eaten==t::creekReading().shredded,"rendered diet agrees with reference");
        std::array<uint16_t,240*240> whole{},split{};
        t::benthos(whole.data(),0,240);
        for(int y=0;y<240;y+=12) t::benthos(split.data()+240*y,y,12);
        check(whole==split,"no seam at band boundaries");
        for(auto& leaf:reference.cycle().leaves) {
            if(!leaf.mass) continue;
            auto p=leaf.position();
            int xy=int(p.x*240)+240*int(p.y*240);
            check(whole[xy]!=0,"visible fragment on tracked trajectory");
            ++hits;
        }
        if(i==5) save(L"fall.png");
        if(i==42) save(L"bite.png");
        if(i==168) save(L"late.png");
        if(i==208) save(L"new.png");
    }
    auto frame=capture;
    t::holdTime(true);
    for(int j=0;j<20;++j){
        bands=0; clockUs+=30000; loop(); Serial.output.clear();
        check(capture==frame,"paused frame remains stationary");
    }
    std::cout<<"PASS: 290 frames; "<<hits<<" leaf centers; whole vs 12-row strips; 20 paused frames\n";
    Gdiplus::GdiplusShutdown(token);
}