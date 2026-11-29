#pragma once
#include <cstdint>

namespace hybrid_oled {
// Pure wireless mode-hotkey decoder. Values match Gamepad::{BUTTON_*,DPAD_*}
// and the RP2040's DeviceDriverType enum. Does not rely on ESP32 firmware
// knowing PS4 or WebApp, and does not consume the gamepad's USB report queue.
namespace hotkeys {
constexpr uint16_t START=0x0080, LB=0x0100, RB=0x0200;
constexpr uint16_t A=0x0001;
constexpr uint8_t UP=0x01, DOWN=0x02, LEFT=0x04, RIGHT=0x08;

inline uint8_t select_mode(uint16_t buttons, uint8_t dpad) {
    if (!(buttons & START)) return 0;
    const bool lb=(buttons & LB)!=0, rb=(buttons & RB)!=0;
    if(lb && rb && dpad==0) return 100; // Web App: START+LB+RB.
    if(dpad==LEFT) {
        if(lb && !rb) return 15; // PS4
        if(rb && !lb) return 6;  // DInput
        if(!lb && !rb) return 5; // PS3
    }
    if(dpad==UP && !rb) return lb ? 16 : 4; // Steam or XInput
    if(dpad==DOWN && !rb) return lb ? 9 : 8; // Wii U or Switch
    if(dpad==RIGHT) {
        if(lb && !rb) return 3; // Xbox OG XRemote
        if(rb && !lb) return 2; // Xbox OG Steel Battalion
        if(!lb && !rb) return 1; // Xbox OG
    }
    if(dpad==0 && !lb && !rb && (buttons & A)) return 7; // PS Classic
    return 0;
}

class Hold {
public:
    uint8_t update(uint16_t buttons, uint8_t dpad, uint32_t now_ms) {
        const uint8_t requested=select_mode(buttons, dpad);
        if(requested != current_) {
            current_=requested;
            since_=now_ms;
            fired_=false;
            return 0;
        }
        if(requested==0 || fired_ || uint32_t(now_ms-since_)<3000u) return 0;
        fired_=true;
        return requested;
    }
private:
    uint8_t current_=0;
    uint32_t since_=0;
    bool fired_=false;
};
} // namespace hotkeys
} // namespace hybrid_oled
