#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
#include <cstring>

// PS4 HID report layouts: compare the public GP2040-CE PS4Driver and Joypad OS
// implementations. These are non-secret controller protocol data; no keys.
namespace ps4_usb_reports {
using InputReport = std::array<uint8_t,64>;

inline void neutral_status(InputReport& report) {
    // Stationary IMU (one G in Z), wired power, and two inactive touch contacts.
    report[23]=0x60; report[24]=0x20;
    report[30]=0x1b;
    report[33]=0;
    report[35]=0x80; report[36]=0xc0; report[37]=0x73; report[38]=0x1d;
    report[39]=0x80; report[40]=0xc0; report[41]=0x73; report[42]=0x1d;
}

constexpr std::array<uint8_t,36> calibration={
    0xfe,0xff,0x0e,0x00,0x04,0x00,0xd4,0x22,
    0x2a,0xdd,0xbb,0x22,0x5e,0xdd,0x81,0x22,
    0x84,0xdd,0x1c,0x02,0x1c,0x02,0x85,0x1f,
    0xb0,0xe0,0xc6,0x20,0xb5,0xe0,0xb1,0x20,
    0x83,0xdf,0x0c,0x00
};
constexpr std::array<uint8_t,47> definition={
    0x21,0x27,0x04,0xef,0x00,0x2c,0x56,0x08,0x00,0x3d,
    0x00,0xe8,0x03,0x04,0x00,0xff,0x7f,0x0d,0x0d,
    0x00,0x00,0x00,0x00,0x0d,0x84,0x03
};
constexpr std::array<uint8_t,15> mac_info={
    0,0,0,0,0,0, 0x08,0x25,0x00, 0,0,0,0,0,0
};
constexpr std::array<uint8_t,48> version_info={
    0x4a,0x75,0x6e,0x20,0x20,0x39,0x20,0x32,
    0x30,0x31,0x37,0,0,0,0,0,
    0x31,0x32,0x3a,0x33,0x36,0x3a,0x34,0x31,
    0,0,0,0,0,0,0,0,0,0x01,0x08,0xb4,0x01,0,0,0,
    0x07,0xa0,0x10,0x20,0x00,0xa0,0x02,0x00
};
template <size_t N>
inline uint16_t copy_payload(const std::array<uint8_t,N>& data, uint8_t* out, uint16_t max_len) {
    if(!out) return 0;
    const auto n=static_cast<uint16_t>(std::min<size_t>(N,max_len));
    std::memcpy(out,data.data(),n);
    return n;
}
inline uint16_t feature(uint8_t report_id,uint8_t* out,uint16_t max_len) {
    switch(report_id) {
        case 0x02: return copy_payload(calibration,out,max_len);
        case 0x03: return copy_payload(definition,out,max_len);
        case 0x12: return copy_payload(mac_info,out,max_len);
        case 0xa3: return copy_payload(version_info,out,max_len);
        default: return 0;
    }
}
inline uint16_t input_payload(const InputReport& report,uint8_t report_id,
                              uint8_t* out,uint16_t max_len) {
    if(!out || (report_id!=0 && report_id!=1)) return 0;
    // TinyUSB prepends a nonzero requested report ID itself.
    const size_t offset=(report_id==1)?1:0;
    const auto n=static_cast<uint16_t>(std::min<size_t>(report.size()-offset,max_len));
    std::memcpy(out,report.data()+offset,n);
    return n;
}
} // namespace ps4_usb_reports
