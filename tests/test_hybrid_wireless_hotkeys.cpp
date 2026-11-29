#include "../Firmware/RP2040/src/HybridOLED/WirelessHotkeys.h"
#include <cassert>
using namespace hybrid_oled::hotkeys;
int main() {
    assert(select_mode(START|LB|RB,0)==100);
    assert(select_mode(START|LB,LEFT)==15);
    assert(select_mode(START,RIGHT)==1);
    assert(select_mode(START,UP)==4);
    assert(select_mode(START|LB,DOWN)==9);
    assert(select_mode(START|LB,UP)==16);
    assert(select_mode(LB|RB,0)==0);
    // Buttons may be reported together with an unrelated system button.
    assert(select_mode(START|LB|RB|0x0400,0)==100);
    Hold h;
    assert(h.update(START|LB|RB,0,10)==0);
    assert(h.update(START|LB|RB,0,2999)==0);
    assert(h.update(START|LB|RB,0,3010)==100);
    assert(h.update(START|LB|RB,0,7010)==0); // No repeat until release.
    assert(h.update(0,0,7011)==0);
    assert(h.update(START|LB,LEFT,7020)==0);
    assert(h.update(START|LB,LEFT,10020)==15);
    // Switching combos mid-hold resets the timer.
    assert(h.update(START|LB|RB,0,12000)==0);
    assert(h.update(START|LB|RB,0,13900)==0);
    assert(h.update(START|LB|RB,0,15000)==100);
    return 0;
}
