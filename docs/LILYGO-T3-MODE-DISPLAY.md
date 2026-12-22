# LilyGO T3 v1.6.1 + RP2040 Zero: mode-display test

This is the original wireless LilyGO prototype, not the separate GP28/29
OLED variant. Wiring stays GP6 SDA -> GPIO21, GP7 SCL -> GPIO22,
GP8 -> ESP32 EN, shared ground and the existing power supply.

## What's changed

The RP2040 is the source of truth for the actual initialized console
output mode. It returns a marker, mode ID and integrity byte in the
three previously reserved bytes of its normal 8-byte feedback report.
The ESP32 reads this report every 500 ms, whether or not a pad is paired
or supports rumble. It never uses its local saved mode to draw the OLED.
An invalid or failed reply shows MODE: UNCONFIRMED / NO MODE.

The screen continues to show real Bluetooth controller connection status.
OLED and gamepad transactions share the existing ESP32 I2C worker;
only one changed OLED page is sent per idle queue pass. Bluetooth/rumble
logic and legacy mode-request behavior are otherwise unchanged. The
old ESP32 firmware can still use the updated RP2040, but cannot display
the authoritative mode without the updated ESP32 firmware.

## Build targets

- RP2040: ESP32_BLUEPAD32_I2C, OGXM_LILYGO_T3_ZERO=ON,
  OGXM_HYBRID_OLED=OFF, MAX_GAMEPADS=1. Use the existing GP6/7 target.
- ESP32: original ESP32 target with sdkconfig.defaults plus
  sdkconfig.lilygo (fresh sdkconfig; Bluepad32 dual-mode Bluetooth,
  400 kHz I2C, internal SSD1306 OLED at 0x3C, LED GPIO25).
  Do not flash a Pico W or stand-alone OLED build.

## Test procedure

1. Keep the last known-good firmware for both boards and do not erase flash.
   Disconnect the common 5V feed before separately powering both boards
   by USB; safest is to program them individually with wiring disconnected.
2. Flash the RP2040 UF2 with BOOT held. Reconnect it and make sure normal
   Xbox-controller input still works before touching the LilyGO.
3. Back up the ESP32 flash. Read the existing partition table and verify
   the app offset/partition size matches the compiled application's
   flasher_args.json before applying the app-only ESP32 update.
   Do not erase NVS / pairing data or flash a merged full-flash image.
4. Reconnect, power up, and check the screen before and after pairing.
   It should show its current console mode even before a pad connects.
5. Hold Start + D-pad Down 3s (Switch Pro). After a reboot and link recovery,
   the screen should show SWITCH PRO. Repeat with Start + D-pad Right
   (Xbox OG), Up (Xbox 360), Left (PS3), Start + LB + Down (Wii U),
   Start + LB + Left (PS4), Start + LB + Up (Steam), and Start + LB + RB
   (Web App). Verify the host sees each corresponding USB mode.
6. Disconnect/reconnect the pad and verify that PAD: WAITING/CONNECTED
   changes without changing the displayed mode. Test rumble if supported.
7. Turn power off and on; verify the saved active mode is displayed.
   A missing RP2040 or incompatible firmware should show NO MODE,
   not the previous console name.

PS4 is still experimental, and console enumeration is not inferred from
the display. This update reports which driver is running, not whether a
particular console has authenticated it. No credentials are included.
