#include "HybridOLED/OledSH1106.h"
#include <hardware/gpio.h>
#include <hardware/i2c.h>
#include <pico/stdlib.h>
#include <cstring>
#include <initializer_list>

namespace hybrid_oled {
namespace {
// This is I2C0. The existing ESP32 uses I2C1 on GP18/19: never touch it.
constexpr unsigned SDA = 28, SCL = 29;
struct Letter { char ch; uint8_t cols[5]; };
constexpr Letter LETTERS[]={
 {' ',{0,0,0,0,0}}, {'-',{8,8,8,8,8}}, {':',{0,0x36,0,0,0}},
 {'>',{8,0x14,0x22,0x41,0}}, {'*',{0x14,8,0x3e,8,0x14}},
 {'0',{0x3e,0x41,0x41,0x3e,0}}, {'1',{0,0x42,0x7f,0x40,0}},
 {'2',{0x62,0x51,0x49,0x46,0}}, {'3',{0x22,0x49,0x49,0x36,0}},
 {'4',{0x18,0x14,0x12,0x7f,0}}, {'5',{0x27,0x45,0x45,0x39,0}},
 {'6',{0x3e,0x49,0x49,0x32,0}}, {'7',{1,0x71,9,5,3}},
 {'8',{0x36,0x49,0x49,0x36,0}}, {'9',{0x26,0x49,0x49,0x3e,0}},
 {'A',{0x7e,0x11,0x11,0x7e,0}}, {'B',{0x7f,0x49,0x49,0x36,0}},
 {'C',{0x3e,0x41,0x41,0x22,0}}, {'D',{0x7f,0x41,0x41,0x3e,0}},
 {'E',{0x7f,0x49,0x49,0x41,0}}, {'F',{0x7f,9,9,1,0}},
 {'G',{0x3e,0x41,0x49,0x7a,0}}, {'H',{0x7f,8,8,0x7f,0}},
 {'I',{0x41,0x7f,0x41,0,0}}, {'J',{0x20,0x40,0x41,0x3f,0}},
 {'K',{0x7f,8,0x14,0x63,0}}, {'L',{0x7f,0x40,0x40,0x40,0}},
 {'M',{0x7f,2,4,2,0x7f}}, {'N',{0x7f,6,0x18,0x7f,0}},
 {'O',{0x3e,0x41,0x41,0x3e,0}}, {'P',{0x7f,9,9,6,0}},
 {'Q',{0x3e,0x41,0x61,0x7e,0}}, {'R',{0x7f,9,0x19,0x66,0}},
 {'S',{0x26,0x49,0x49,0x32,0}}, {'T',{1,1,0x7f,1,1}},
 {'U',{0x3f,0x40,0x40,0x3f,0}}, {'V',{0x1f,0x20,0x40,0x20,0x1f}},
 {'W',{0x7f,0x20,0x18,0x20,0x7f}}, {'X',{0x63,0x14,8,0x14,0x63}},
 {'Y',{7,8,0x70,8,7}}, {'Z',{0x61,0x51,0x49,0x45,0x43}}
};
const uint8_t* letter(char c) {
    for(const auto& glyph:LETTERS) if(glyph.ch==c) return glyph.cols;
    return LETTERS[0].cols; // Unknown symbols appear as blanks.
}
} // anonymous namespace

bool OledSH1106::begin() {
    i2c_init(i2c0, 400000);
    gpio_set_function(SDA, GPIO_FUNC_I2C);
    gpio_set_function(SCL, GPIO_FUNC_I2C);
    gpio_pull_up(SDA);
    gpio_pull_up(SCL);
    const uint8_t probe[] = {0x00, 0xae};
    for (uint8_t a : {uint8_t(0x3c), uint8_t(0x3d)}) {
        if (i2c_write_timeout_us(i2c0, a, probe, sizeof(probe), false, 3000) == 2) {
            address_ = a; present_ = true; break;
        }
    }
    if (!present_) return false;
    // SH1106 128x64 panel, common 1.3" four-pin I2C module.
    const uint8_t commands[] = {
        0xae, 0xd5, 0x80, 0xa8, 0x3f, 0xd3, 0x00, 0x40,
        0xad, 0x8b, 0xa1, 0xc8, 0xda, 0x12, 0x81, 0x7f,
        0xd9, 0x22, 0xdb, 0x20, 0xa4, 0xa6
    };
    for (uint8_t c : commands) command(c);
    clear();
    // Push all pages during initialization (normal runtime sends one per poll).
    for (unsigned n=0; n<8; ++n) send_one_page();
    command(0xaf);
    return true;
}
void OledSH1106::command(uint8_t c) {
    if (!present_) return;
    const uint8_t buffer[2] = {0x00, c};
    i2c_write_timeout_us(i2c0, address_, buffer, sizeof(buffer), false, 3000);
}
void OledSH1106::data(const uint8_t* src, unsigned count) {
    for (unsigned i=0; i<count; i+=16) {
        const unsigned n = (count-i>16)?16:count-i;
        uint8_t bytes[17] = {0x40};
        std::memcpy(bytes+1, src+i, n);
        i2c_write_timeout_us(i2c0, address_, bytes, n+1, false, 3000);
    }
}
void OledSH1106::clear() {
    std::memset(pixels_, 0, sizeof(pixels_));
    dirty_=0xff;
}
void OledSH1106::pixel(int x, int y) {
    if (x<0 || x>=128 || y<0 || y>=64) return;
    pixels_[(y/8)*128+x] |= static_cast<uint8_t>(1u<<(y&7));
    dirty_ |= static_cast<uint8_t>(1u<<(y/8));
}
void OledSH1106::text(int x, int y, const char* value) {
    while (*value && x+4<128) {
        const uint8_t* cols=letter(*value++);
        for (int dx=0; dx<5; ++dx)
            for (int dy=0; dy<7; ++dy)
                if ((cols[dx]>>dy)&1) pixel(x+dx, y+dy);
        x+=6;
    }
}
void OledSH1106::line(int y) {
    for(int x=0;x<128;++x) pixel(x,y);
}
void OledSH1106::send_one_page() {
    if (!present_ || !dirty_) return;
    for(unsigned page=0;page<8;++page) {
        const uint8_t mask=static_cast<uint8_t>(1u<<page);
        if(!(dirty_&mask))continue;
        dirty_ &= static_cast<uint8_t>(~mask);
        command(static_cast<uint8_t>(0xb0|page));
        // SH1106 has 132 columns; physical 128-pixel window begins at column 2.
        command(0x02); command(0x10);
        data(pixels_+128*page,128);
        break;
    }
}
} // namespace hybrid_oled
