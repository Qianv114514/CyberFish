#pragma once
#include <cstdint>
namespace cyberfish::tour {
struct Rotation {
    static constexpr unsigned period=15000000U;
    unsigned scene{}, elapsed{};
    bool automatic=true;
    void advance(unsigned delta) {
        if (!automatic) return;
        // Reduce the delta first to avoid overflow after a delayed frame.
        scene=(scene+delta/period)%6;
        elapsed+=delta%period;
        if (elapsed>=period) { elapsed-=period; scene=(scene+1)%6; }
    }
    void command(int key) {
        if(key>='1' && key<='6') { scene=key-'1'; automatic=false; elapsed=0; }
        else if(key=='a') { automatic=true; elapsed=0; }
    }
};
void backdrop(uint16_t* data,int top,int rows);
}
