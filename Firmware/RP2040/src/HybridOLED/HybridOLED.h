#pragma once
#include <cstdint>
#include "USBDevice/DeviceDriver/DeviceDriverTypes.h"

namespace hybrid_oled {
void initialize(DeviceDriverType mode);
void poll();
// Called only after receiving a complete gamepad packet on the ESP32 I2C bus.
// Reports transport traffic, not a claim that a Bluetooth controller is paired.
void note_esp_packet();
void note_wireless_buttons(uint16_t buttons, uint8_t dpad);
}
