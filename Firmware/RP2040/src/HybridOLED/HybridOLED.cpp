// OLED front panel for the RP2040 Zero + ESP32 wireless OGX-Mini.
// Auth remains on the RP2040; ESP32 Bluetooth firmware and I2C1 are untouched.
#include "HybridOLED/HybridOLED.h"
#include "HybridOLED/MenuLogic.h"
#include "HybridOLED/OledSH1106.h"
#include "Board/board_api.h"
#include "Board/esp32_api.h"
#include "UserSettings/UserSettings.h"
#include "UserSettings/NVSTool.h"
#include <hardware/gpio.h>
#include <pico/stdlib.h>
#include <atomic>
#include <cstdint>
#include <cstdio>

namespace hybrid_oled {
namespace {
constexpr unsigned NEXT_PIN=14, SELECT_PIN=15;
constexpr uint32_t DEBOUNCE_MS=35;
constexpr const char* PREVIOUS_OUTPUT_KEY="hyb_prev";
std::atomic<uint32_t> last_packet_ms{0};
MenuLogic menu;
OledSH1106 oled;
bool active=false, started_webapp=false, redraw=true, last_link=false;
uint16_t live_buttons=0;
uint8_t live_dpad=0;
uint32_t last_frame=0, notice_until=0, last_page_send=0;
const char* notice_text=nullptr;

struct Button {
    unsigned pin;
    bool raw=false, stable=false;
    uint32_t last_change=0;
    void begin() {
        gpio_init(pin);
        gpio_set_dir(pin,GPIO_IN);
        gpio_pull_up(pin); // Active-low button to ground; no resistors required.
    }
    bool pressed(uint32_t now) {
        const bool down=!gpio_get(pin);
        if(down!=raw){raw=down;last_change=now;}
        if(down!=stable && now-last_change>=DEBOUNCE_MS) {
            stable=down;
            return down;
        }
        return false;
    }
};
Button next{NEXT_PIN}, select{SELECT_PIN};

void notice(const char* value,uint32_t now) {
    notice_text=value; notice_until=now+1600;
    redraw=true;
}
void draw(bool link,uint32_t now) {
    oled.clear();
    oled.text(0,0,"OGX MINI WIRELESS");
    oled.text(0,10,link?"ESP32 I2C: DATA":"ESP32 I2C: WAIT");
    char keys[32];
    std::snprintf(keys, sizeof(keys), "S:%u L:%u R:%u D:%02X",
        (live_buttons & 0x0080u) ? 1u : 0u,
        (live_buttons & 0x0100u) ? 1u : 0u,
        (live_buttons & 0x0200u) ? 1u : 0u,
        static_cast<unsigned>(live_dpad));
    oled.text(0,20,keys);
    oled.line(31);
    if(menu.page()==Page::Output) {
        oled.text(0,36,"SELECT OUTPUT");
        oled.text(0,46,menu.output_name());
        oled.text(0,57,"A:NEXT B:BACK");
    } else {
        const char* options[]={"OUTPUT","SAVE","BT RESTART","WEB APP"};
        oled.text(0,36,">");
        oled.text(8,36,options[menu.choice()]);
        oled.text(0,47,"MODE:");
        oled.text(36,47,menu.output_name());
        oled.text(0,57,notice_text?notice_text:"A:NEXT B:OK");
    }
    last_frame=now; redraw=false;
}
}

void note_esp_packet() {
    last_packet_ms.store(time_us_32()/1000, std::memory_order_relaxed);
}
void note_wireless_buttons(uint16_t buttons, uint8_t dpad) {
    if(live_buttons!=buttons || live_dpad!=dpad) {
        live_buttons=buttons; live_dpad=dpad; redraw=true;
    }
}
void initialize(DeviceDriverType mode) {
    uint8_t saved=static_cast<uint8_t>(mode);
    started_webapp=(mode==DeviceDriverType::WEBAPP);
    if(started_webapp) {
        // Entering the web app changes USB descriptors; remember the last
        // console mode so SAVE on the OLED can return without a controller.
        saved=static_cast<uint8_t>(DeviceDriverType::XBOXOG);
        uint8_t from_nvs=saved;
        if(NVSTool::get_instance().read(PREVIOUS_OUTPUT_KEY,&from_nvs,1) &&
           from_nvs!=static_cast<uint8_t>(DeviceDriverType::WEBAPP) &&
           UserSettings::get_instance().is_valid_driver(static_cast<DeviceDriverType>(from_nvs)))
            saved=from_nvs;
    }
    menu.begin(saved);
    active=oled.begin();
    if(!active)return;
    next.begin();select.begin();
    draw(false,board_api::ms_since_boot());
}
void poll() {
    if(!active)return;
    const uint32_t now=board_api::ms_since_boot();
    if(next.pressed(now)) {
        menu.next(); notice_text=nullptr; redraw=true;
    }
    if(select.pressed(now)) {
        redraw=true;
        switch(menu.select()) {
            case Action::Save:
                if(menu.changed() || started_webapp) {
                    UserSettings::get_instance().store_driver_type(
                        static_cast<DeviceDriverType>(menu.output()));
                    // store_driver_type writes NVS and reboots; it never returns.
                } else notice("ALREADY SAVED",now);
                break;
            case Action::RestartBluetooth:
                notice("RESTARTING BT",now);
                // Explicit user action: reset ESP32 but preserve pairing keys.
                // The I2C slave on the RP2040 is unaffected.
                esp32_api::reset();
                last_packet_ms.store(0,std::memory_order_relaxed);
                notice("BT RESTARTED",board_api::ms_since_boot());
                break;
            case Action::WebApp: {
                if(started_webapp) { notice("IN WEB APP",now); break; }
                const uint8_t previous=menu.output();
                if(!NVSTool::get_instance().write(PREVIOUS_OUTPUT_KEY,&previous,1)){
                    notice("SAVE ERROR",now); break;
                }
                UserSettings::get_instance().store_driver_type(DeviceDriverType::WEBAPP);
                break;
            }
            case Action::None:break;
        }
    }
    const uint32_t last=last_packet_ms.load(std::memory_order_relaxed);
    const bool link=(last!=0 && now-last<2000);
    if(link!=last_link){last_link=link;redraw=true;}
    if(notice_text && static_cast<int32_t>(notice_until-now)<=0) {
        notice_text=nullptr;redraw=true;
    }
    if(redraw && now-last_frame>=45)draw(link,now);
    // Only one 8-row page per tick; keep USB processing more important than OLED.
    if(now-last_page_send>=5) {oled.send_one_page();last_page_send=now;}
}
} // namespace hybrid_oled
