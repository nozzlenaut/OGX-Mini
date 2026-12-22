#pragma once
// SSD1306 128x64, LilyGO T3 v1.6.1. All transactions run on the existing
// ESP32 I2C worker, sharing GPIO21/22 with the RP2040 at a different address.
#include <cstdint>
#include <cstddef>
#include <cstring>
#include "../../../Common/LilyGoModeStatus.h"

namespace ogxm_lilygo_oled {
using Writer = bool (*)(const uint8_t*, size_t);
struct Glyph { char ch; uint8_t r[7]; };
static constexpr Glyph FONT[] = {
  {' ',{0,0,0,0,0,0,0}},
  {'A',{14,17,17,31,17,17,17}},
  {'B',{30,17,17,30,17,17,30}},
  {'C',{14,17,16,16,16,17,14}},
  {'D',{30,17,17,17,17,17,30}},
  {'E',{31,16,16,30,16,16,31}},
  {'F',{31,16,16,30,16,16,16}},
  {'G',{14,17,16,23,17,17,15}},
  {'H',{17,17,17,31,17,17,17}},
  {'I',{14,4,4,4,4,4,14}},
  {'J',{1,1,1,1,17,17,14}},
  {'K',{17,18,20,24,20,18,17}},
  {'L',{16,16,16,16,16,16,31}},
  {'M',{17,27,21,21,17,17,17}},
  {'N',{17,25,21,19,17,17,17}},
  {'O',{14,17,17,17,17,17,14}},
  {'P',{30,17,17,30,16,16,16}},
  {'Q',{14,17,17,17,21,18,13}},
  {'R',{30,17,17,30,20,18,17}},
  {'S',{15,16,16,14,1,1,30}},
  {'T',{31,4,4,4,4,4,4}},
  {'U',{17,17,17,17,17,17,14}},
  {'V',{17,17,17,17,17,10,4}},
  {'W',{17,17,17,21,21,21,10}},
  {'X',{17,17,10,4,10,17,17}},
  {'Y',{17,17,10,4,4,4,4}},
  {'Z',{31,1,2,4,8,16,31}},
  {'0',{14,17,19,21,25,17,14}},
  {'1',{4,12,4,4,4,4,14}},
  {'2',{14,17,1,2,4,8,31}},
  {'3',{30,1,1,14,1,1,30}},
  {'4',{2,6,10,18,31,2,2}},
  {'5',{31,16,16,30,1,1,30}},
  {'6',{14,16,16,30,17,17,14}},
  {'7',{31,1,2,4,8,8,8}},
  {'8',{14,17,17,14,17,17,14}},
  {'9',{14,17,17,15,1,1,14}},
  {':',{0,4,4,0,4,4,0}},
  {'+',{0,4,4,31,4,4,0}},
  {'-',{0,0,0,31,0,0,0}},
  {'/',{1,1,2,4,8,16,16}},
  {'.',{0,0,0,0,0,12,12}},
  {'?',{14,17,1,2,4,0,4}},
};

inline void pixel(uint8_t frame[1024], int x, int y) {
  if (x >= 0 && x < 128 && y >= 0 && y < 64)
    frame[(y / 8) * 128 + x] |= static_cast<uint8_t>(1u << (y % 8));
}
inline void character(uint8_t frame[1024], int x, int y, char c, int scale) {
  const Glyph* glyph = &FONT[0];
  for (const auto& g : FONT) if (g.ch == c) { glyph = &g; break; }
  for (int ry = 0; ry < 7; ++ry) for (int rx = 0; rx < 5; ++rx)
    if (glyph->r[ry] & (1u << (4-rx)))
      for (int sy=0;sy<scale;++sy) for (int sx=0;sx<scale;++sx)
        pixel(frame, x + rx*scale+sx, y + ry*scale+sy);
}
inline void print(uint8_t frame[1024], int x, int y, const char* s, int scale=1) {
  for (; *s && x + 5*scale <= 128; ++s, x += 6*scale)
    character(frame,x,y,*s,scale);
}


class Display {
public:
    // Build a new frame only when status changes. Never display a stale
    // console name following a failed or invalid feedback read.
    void set_status(uint8_t mode, bool connected) {
        if (updated_ && mode == mode_ && connected == connected_) return;
        updated_ = true;
        mode_ = mode;
        connected_ = connected;
        uint8_t next[1024]{};
        print(next, 0, 0, mode ? "MODE: RP2040" : "MODE: UNCONFIRMED");
        print(next, 0, 12, lilygo_status::name(mode), 2);
        print(next, 0, 30, connected ? "PAD: CONNECTED" : "PAD: WAITING");
        print(next, 0, 40, "HOLD START+DPAD 3S");
        print(next, 0, 49, "UP 360   RIGHT OG");
        print(next, 0, 57, "DOWN SW  LEFT PS3");
        for (uint8_t page=0; page<8; ++page) {
            if (std::memcmp(frame_+128*page, next+128*page, 128) != 0) {
                std::memcpy(frame_+128*page, next+128*page, 128);
                dirty_ |= static_cast<uint8_t>(1u << page);
            }
        }
    }

    bool begin(Writer write) {
        if (ready_) return true;
        static constexpr uint8_t init[] = {
            0x00, 0xAE, 0xD5,0x80, 0xA8,0x3F, 0xD3,0x00, 0x40,
            0x8D,0x14, 0x20,0x02, 0xA1, 0xC8, 0xDA,0x12,
            0x81,0x9F, 0xD9,0xF1, 0xDB,0x40, 0xA4, 0xA6, 0xAF
        };
        ready_ = write(init, sizeof(init));
        if (ready_) dirty_ = 0xFF;
        return ready_;
    }

    // Write at most one changed page per pass, letting the input queue run
    // before each page. On bus error reinitialize on the next status poll.
    void service(Writer write) {
        if (!ready_ || !dirty_) return;
        for (uint8_t page = 0; page < 8; ++page) {
            const uint8_t bit = static_cast<uint8_t>(1u << page);
            if (!(dirty_ & bit)) continue;
            const uint8_t commands[] = {0x00, static_cast<uint8_t>(0xB0 | page), 0x00, 0x10};
            if (!write(commands, sizeof(commands))) { ready_ = false; return; }
            uint8_t packet[17] = {0x40};
            for (unsigned x = 0; x < 128; x += 16) {
                std::memcpy(packet + 1, frame_ + page*128 + x, 16);
                if (!write(packet, sizeof(packet))) { ready_ = false; return; }
            }
            dirty_ &= static_cast<uint8_t>(~bit);
            return;
        }
    }
private:
    uint8_t frame_[1024]{};
    uint8_t dirty_ = 0;
    uint8_t mode_ = 0;
    bool connected_ = false;
    bool updated_ = false;
    bool ready_ = false;
};
} // namespace ogxm_lilygo_oled
