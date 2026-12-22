#pragma once
#include <cstdint>

namespace lilygo_status {
// Versioned extension to the existing three reserved feedback bytes.
// Legacy readers ignore these bytes; legacy senders return zeroes.
constexpr uint8_t marker = 0xA7;

constexpr bool supported(uint8_t id) {
    return (id >= 1 && id <= 9) || id == 15 || id == 16 || id == 100;
}

inline void encode(uint8_t* bytes, uint8_t active_mode) {
    bytes[0] = marker;
    bytes[1] = active_mode;
    bytes[2] = static_cast<uint8_t>(active_mode ^ 0xFFu);
}

// Zero means no verified mode: don't display a cached console selection.
inline uint8_t decode(const uint8_t* bytes) {
    if (bytes[0] != marker ||
        bytes[2] != static_cast<uint8_t>(bytes[1] ^ 0xFFu) ||
        !supported(bytes[1])) return 0;
    return bytes[1];
}

constexpr const char* name(uint8_t id) {
    switch (id) {
        case 1:   return "XBOX OG";
        case 2:   return "XBOX OG SB";
        case 3:   return "XBOX OG XR";
        case 4:   return "XBOX 360";
        case 5:   return "PS3";
        case 6:   return "PC DINPUT";
        case 7:   return "PS CLASSIC";
        case 8:   return "SWITCH PRO";
        case 9:   return "WII U";
        case 15:  return "PS4";
        case 16:  return "STEAM";
        case 100: return "WEB APP";
        default:  return "NO MODE";
    }
}
} // namespace lilygo_status
