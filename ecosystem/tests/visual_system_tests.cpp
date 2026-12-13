#include "visual_system.hpp"
#include <cstdlib>
#include <iostream>
using namespace cyberfish::eco;
void check(bool v,const char* label){if(!v){std::cerr<<"FAIL: "<<label<<'\n';std::exit(1);}}
int main(){
    VisualSystem v;
    check(v.preset()==VisualPreset::Natural&&v.quality()==VisualQuality::Balanced,"default keeps baseline rendering");
    v.nextPreset(); check(v.preset()==VisualPreset::Cinematic,"cinematic preset selectable");
    v.nextPreset(); check(v.preset()==VisualPreset::Artistic&&v.style().tint.a>0,"artistic tint is nonzero");
    v.nextPreset(); check(v.preset()==VisualPreset::Scientific&&v.style().horizontalLayers==2,"scientific layer overlay selectable");
    v.nextPreset(); check(v.preset()==VisualPreset::Natural,"preset cycle wraps");
    v.nextQuality(); check(v.quality()==VisualQuality::High,"quality cycle selects high");
    v.nextQuality(); check(v.quality()==VisualQuality::Performance,"quality cycle selects performance");
    check(v.style().tint.a==0&&v.style().horizontalLayers==0,"performance quality disables extra effects");
    std::cout<<"PASS: display-only visual presets and quality fallbacks\n";
}
