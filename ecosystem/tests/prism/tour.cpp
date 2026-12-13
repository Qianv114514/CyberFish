#include "Arduino_GFX_Library.h"
#include "prism_tour.hpp"
#include <fstream>
#include <set>
#include <iostream>
void setup();
void loop();
int main(int argc,char** argv) {
    using namespace cyberfish::tour;
    if (argc!=2) return 1;
    Rotation cycle;
    cycle.advance(14999999);
    if (cycle.scene!=0) return 2;
    cycle.advance(1);
    if (cycle.scene!=1) return 3;
    cycle.command('6');
    cycle.advance(18000000);
    if (cycle.scene!=5 || cycle.automatic) return 4;
    cycle.command('a');
    cycle.advance(15000000);
    if (cycle.scene!=0 || !cycle.automatic) return 5;
    clockUs=0xfff00000U;
    setup();
    std::set<unsigned> fingerprints;
    unsigned stamp=clockUs;
    for(int s=0;s<6;++s) {
        Serial.input='1'+s;
        auto first=capture;
        int maxChanged=0;
        for(int i=0;i<120;++i) {
            clockUs=(stamp+=50000);
            bands=0;
            loop();
            if(bands!=20) return 6;
            if(!i) first=capture;
            int changed=0;
            for (unsigned j=0;j<capture.size();++j) changed+=capture[j]!=first[j];
            maxChanged=std::max(maxChanged,changed);
            if (i==48 || i==99) {
                const auto path=std::string(argv[1])+"/"+std::to_string(s+1)+"-"+std::to_string(i)+".raw";
                std::ofstream out(path,std::ios::binary);
                out.write(reinterpret_cast<const char*>(capture.data()),sizeof(capture));
                if(!out) return 7;
            }
        }
        unsigned hash=0;
        for(auto c:capture) hash=hash*31u+c;
        fingerprints.insert(hash);
        std::cout<<s+1<<" changed="<<maxChanged<<" hash="<<hash<<'\n';
        if(maxChanged<200 || Serial.output.find("scene="+std::to_string(s+1)+" ")==std::string::npos) return 8;
    }
    return fingerprints.size()==6 ? 0:9;
}
