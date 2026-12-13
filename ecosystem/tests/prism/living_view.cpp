#include "Arduino_GFX_Library.h"
#include "living_view.hpp"
#include <iostream>
void setup();
void loop();
int main() {
    namespace v=cyberfish::tour;
    setup();
    auto advance=[](int key,int frames) {
        Serial.input=key;
        while(frames--) {
            clockUs+=30000; // plus 20 ms in the mock LCD
            bands=0;
            loop();
            if(bands!=20) std::abort();
            Serial.output.clear();
        }
    };
    clockUs=20000;
    advance('1',40);
    const auto first=v::creekReading();
    auto brightness=[] {
        unsigned sum=0;
        for(auto p:capture) sum+=(p>>11)+((p>>5)&63)+(p&31);
        return sum;
    };
    const auto noon=brightness();
    if(first.fleas==0 || first.scuds!=5 || first.population!=10 || v::rotating()) return 5;
    v::holdTime(true);
    advance('2',5);
    if(v::creekReading().tick!=first.tick || v::previewTick(false)!=0) return 7;
    v::holdTime(false);
    advance('4',80);
    if(v::currentScene()!=3 || v::creekReading().tick!=first.tick+80 || v::previewTick(true)) return 1;
    v::daylight(false);
    advance('2',400);
    auto now=v::creekReading();
    if(now.total!=1000000 || now.light>.01F || now.recycled<=first.recycled || v::previewTick(false)!=400) return 2;
    v::holdTime(true);
    advance('1',1);
    const auto night=brightness();
    std::cout<<"RGB565 noon="<<noon<<" dark="<<night<<std::endl;
    if(night>=noon*.82 || night<noon*.35) return 9;
    v::holdTime(false);
    v::daylight(true);
    advance('6',400);
    if(v::creekReading().light<.1F || v::previewTick(true)!=400 || v::previewTick(false)!=400) return 3;
    advance('a',310);
    if(v::currentScene()!=0 || !v::rotating()) return 4;
    advance('1',600);
    const auto end=v::creekReading();
    if(!end.catches || !end.births || !end.shredded) return 6;
    cyberfish::eco::LivingTank control;
    for(unsigned i=0;i<1830;++i) {
        if(i==120) control.setLight(false);
        if(i==520) control.setLight(true);
        control.step();
    }
    if(end.tick!=1830 || end.stock!=control.cycle().stock || end.catches!=control.cycle().catches) return 8;
    std::cout<<"PASS creek equals uninterrupted control, isolated previews, pause, lights and rotation\n";
}
