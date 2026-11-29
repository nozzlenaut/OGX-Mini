# OGX-Mini RP2040 Zero + ESP32 wireless + OLED + experimental PS4 authentication

This branch **ports** the earlier Pico W menu concept to Dalton's original
RP2040 Zero/ESP32 I2C adapter. The Pico W SH1107 firmware is for a different
board and should **not** be flashed onto the RP2040 Zero.

## Hardware and wiring

Keep the ESP32 board, its Bluetooth firmware, and original wired connections
unchanged. This build adds an optional four-wire SH1106 128x64 OLED display
(commonly sold as 1.3 inch), on a **separate** I2C bus.

| Component | RP2040 Zero |
|---|---|
| OLED GND | GND |
| OLED VCC | 3.3V (verify the module's power requirement) |
| OLED SDA | GP28 (I2C0) |
| OLED SCL | GP29 (I2C0) |
| NEXT button | GP14 to GND (internal pull-up) |
| SELECT button | GP15 to GND (internal pull-up) |
| Existing ESP32 link | GP18 SDA / GP19 SCL (I2C1; unchanged) |

Check that the board really is the RP2040 Zero with **2 MiB flash**, and
confirm the screen controller is SH1106. SSD1306, SH1107 and 64x128 panels
need a different display driver.

## OLED two-button menu

NEXT (GP14) cycles main choices or output modes.
SELECT (GP15) enters a choice or confirms selection.

- OUTPUT: Xbox OG, Xbox 360/XInput, PS3, PS4, Switch, Wii U,
  DInput, PS Classic and Steam. Choose an output, press SELECT to
  return to main menu, then SAVE to reboot using it.
- SAVE: writes the selected output to NVS and reboots. From USB WEB APP
  mode, SAVE restores the console output held in a separate NVS key.
- BT RESTART: power-cycles the attached ESP32 to restore a troubled wireless
  link. It does **not** erase pairing keys or put a controller into pairing
  mode.
- WEB APP: remembers the current console mode and enters the existing USB
  configuration mode. Press SAVE on the OLED to exit.

The display's `ESP32 I2C: DATA/WAIT` line reports I2C gamepad packets from the
ESP32. It is deliberately **not** presented as Bluetooth pairing status.
PS4 local credential signing still runs on core 1 and is unchanged by OLED.

## Flash / credentials

Use a successful CI-produced UF2 from the `verify-wireless-oled-ps4`
workflow, for board `ESP32_BLUEPAD32_I2C` with `OGXM_HYBRID_OLED=ON`.
If credentials are not provisioned, provision them separately following
[PS4 local auth](PS4-LOCAL-AUTH.md). Never commit private keys or credential UF2s.

Flashing normal RP2040 firmware should leave the existing dedicated key
sector untouched, but keep a backup of your original tested working UF2.
Use your existing ESP32 firmware; this branch does not modify it.

## No OLED buttons? Controller shortcuts work

The RP2040 now independently detects the *wireless gamepad* mode combos on
Core0 even if you have no external OLED menu buttons. It also ignores the
ESP32's periodic `SET_DRIVER` reports, since older ESP32 Bluetooth builds
may not know Web App or PS4 modes and would immediately switch the RP2040
back. **Do not reflash the ESP32.** The wireless controller connection and
rumble packet path are unchanged.

- **Web App:** Start + LB + RB for at least 3 seconds, then open
  https://megacadedev.github.io/OGX-Mini-2026-WebApp/
  on a PC and select USB connection.
- **PS4:** Start + LB + D-pad Left, at least 3 seconds.
- **Original Xbox:** Start + D-pad Right, at least 3 seconds, to leave Web App.

Web App is a **USB mode** (Windows should detect a different USB interface).
The public web app does not necessarily include all custom PS4 output modes,
so use controller shortcuts to choose PS4. Tests cannot prove the PS4 keys
are recognized by the actual console.

The OLED menu and genuine PS4 console authentication are **not hardware
verified**. Test modes before relying on them, and confirm the adapter
does not time out after more than 8 minutes on a PS4.

## Buttonless troubleshooting

The OLED now shows live input indicators in the third line: `S:1` for
Start/Menu, `L:1` for LB, `R:1` for RB, and `D:04` for Left on the d-pad.
If these never change while pressing controller buttons, the wireless I2C
input path or button mapping needs debugging before mode changes can work.
Rumble is **temporarily silenced** in this experimental RP2040 hybrid build
to prevent an old ESP32 firmware from repeatedly playing a latched rumble
command. This does not disable wireless input or pairing.
