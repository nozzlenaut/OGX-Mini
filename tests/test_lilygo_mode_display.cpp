#include "../Firmware/Common/LilyGoModeStatus.h"
#include "../Firmware/ESP32/main/I2CDriver/StatusOLED.h"
#include "../Firmware/RP2040/src/HybridOLED/WirelessHotkeys.h"
#include <cassert>
#include <cstring>
#include <cstddef>

namespace {
unsigned writes = 0;
unsigned page_commands = 0;
bool bus_ok = true;
bool fake_write(const uint8_t* data, size_t n) {
    ++writes;
    if (n == 4 && data[0] == 0 && (data[1] & 0xF8) == 0xB0)
        ++page_commands;
    return bus_ok;
}
}

int main() {
    using namespace lilygo_status;
    const uint8_t modes[] = {1,2,3,4,5,6,7,8,9,15,16,100};
    for (uint8_t id : modes) {
        uint8_t bytes[3] = {};
        encode(bytes, id);
        assert(decode(bytes) == id);
        assert(std::strlen(name(id)) <= 10); // 2x OLED text fits in 128 pixels.
        bytes[2] ^= 1;
        assert(decode(bytes) == 0);
    }
    const uint8_t old_reply[3] = {};
    assert(decode(old_reply) == 0);
    uint8_t invalid[3];
    encode(invalid, 99);
    assert(decode(invalid) == 0);
    using namespace hybrid_oled::hotkeys;
    assert(select_mode(START, DOWN) == 8);
    assert(select_mode(START|LB, DOWN) == 9);
    assert(select_mode(START|LB, LEFT) == 15);
    assert(select_mode(START|LB|RB, 0) == 100);

    ogxm_lilygo_oled::Display display;
    display.set_status(0, false);
    assert(display.begin(fake_write));
    const unsigned init_writes = writes;
    display.service(fake_write);
    assert(writes == init_writes + 9 && page_commands == 1); // one page per pass
    for (int i=0; i<7; ++i) display.service(fake_write);
    assert(page_commands == 8);
    unsigned before = writes;
    display.service(fake_write);
    assert(writes == before); // steady display causes no I2C traffic

    display.set_status(8, true);
    display.service(fake_write);
    assert(writes > before);
    for (int i=0; i<8; ++i) display.service(fake_write);
    before = writes;
    display.set_status(8, true);
    display.service(fake_write);
    assert(writes == before);
    display.set_status(0, true); // lost RP feedback; remove old mode
    bus_ok = false;
    display.service(fake_write);
    before = writes;
    display.service(fake_write);
    assert(writes == before); // stop retries until slow RP status poll
    bus_ok = true;
    assert(display.begin(fake_write));
    const unsigned previous_pages = page_commands;
    for (int i=0; i<8; ++i) display.service(fake_write);
    assert(page_commands == previous_pages + 8);
}
