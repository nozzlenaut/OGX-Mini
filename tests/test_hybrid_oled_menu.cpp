#include "../Firmware/RP2040/src/HybridOLED/MenuLogic.h"
#include <cassert>
int main() {
    using namespace hybrid_oled;
    MenuLogic m;
    m.begin(1);
    assert(m.output()==1 && !m.changed());
    assert(m.select()==Action::None && m.page()==Page::Output);
    const uint8_t expected[]={4,5,15,8,9,6,7,16,1};
    for(uint8_t id:expected){m.next();assert(m.output()==id);}
    m.next();m.next();m.next(); // XInput -> PS3 -> PS4.
    assert(m.output()==15 && m.changed());
    assert(m.select()==Action::None && m.page()==Page::Main);
    m.next(); assert(m.select()==Action::Save);
    m.next(); assert(m.select()==Action::RestartBluetooth);
    m.next(); assert(m.select()==Action::WebApp);
    m.begin(15);assert(m.output()==15 && !m.changed());
    return 0;
}
