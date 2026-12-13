#include "cyberfish/ecosystem_small_status.hpp"
#include <array>

namespace cyberfish::eco {
namespace {
constexpr unsigned side=240,rows=12;
constexpr std::uint16_t background=0x08e3,ink=0xd75a;
constexpr std::array<std::uint16_t,10> numbers{
    075557,026227,071747,071717,055711,074717,074757,071111,075757,075717
};
std::uint16_t glyph(char c) noexcept {
    if (c>='0' && c<='9') return numbers[c-'0'];
    switch(c) {
        case 'O': return 075557;
        case 'C': return 074447;
        case 'L': return 044447;
        case 'R': return 065655;
        case 'F': return 074644;
        case 'D': return 065556;
        case 'U': return 055557;
        case 'N': return 057755;
        case 'P': return 075744;
        case 'A': return 025755;
        case 'S': return 074717;
        case 'E': return 074647;
        default: return 0;
    }
}
void word(ArrayView<std::uint16_t> band,unsigned x,const char* label) noexcept {
    for (;*label;++label,x+=8) {
        const auto bits=glyph(*label);
        for (unsigned y=0;y<5;++y) {
            for (unsigned u=0;u<3;++u) {
                if (!(bits&(1U<<(14-y*3-u)))) continue;
                const auto i=(1+y*2)*side+x+u*2;
                band[i]=band[i+1]=band[i+side]=band[i+side+1]=ink;
            }
        }
    }
}
void percent(ArrayView<std::uint16_t> band,unsigned x,float value) noexcept {
    const auto n=static_cast<unsigned>(std::clamp(value,0.F,1.F)*100+.5F);
    const char text[]{n==100?'1':' ',static_cast<char>('0'+n/10%10),static_cast<char>('0'+n%10),0};
    word(band,x,text);
}
}
bool renderSmallStatus(ArrayView<std::uint16_t> band,const EcosystemState& s) noexcept {
    if (band.size()<side*rows) return false;
    std::fill_n(band.begin(),side*rows,background);
    word(band,6,"O2"); percent(band,27,s.environment.oxygen);
    word(band,62,"CLR"); percent(band,86,s.environment.clarity);
    word(band,122,"FOOD"); percent(band,157,s.resources.feed[static_cast<unsigned>(s.settings.food)].amount);
    word(band,191,s.settings.paused?"PAUSE":"RUN");
    return true;
}
}
