#pragma once
#include <cstdint>

namespace hybrid_oled {
// 128x64 SH1106 four-wire (GND/VCC/SDA/SCL) 1.3-inch I2C OLED.
// RP2040 Zero: SDA GP28 / SCL GP29, a separate bus from the ESP32 GP18/19.
class OledSH1106 {
public:
    bool begin();
    bool present() const { return present_; }
    void clear();
    void text(int x, int y, const char* string);
    void line(int y);
    void send_one_page();
private:
    void pixel(int x, int y);
    void command(uint8_t cmd);
    void data(const uint8_t* src, unsigned count);
    bool present_ = false;
    uint8_t address_ = 0x3c;
    uint8_t pixels_[128 * 64 / 8]{};
    uint8_t dirty_ = 0xff;
};
} // namespace hybrid_oled
