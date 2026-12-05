# Experimental native Wii U Pro output (original ESP32)

**Not hardware validated.** This branch adds a separate build, not another USB mode. Do not flash the RP2040 Zero with ESP32 firmware or replace your known-good ESP32 build without backing it up. Existing hybrid firmware, OLED controls, and USB console profiles are untouched.

## Build (Linux/WSL with ESP-IDF 5.5+, git, Python 3, make and a C compiler)

From the OGX-Mini repository root:

```sh
python3 Firmware/ESP32_WiiU/build.py --profile pro --workdir /tmp/ogx-wiiu-pro
```

The wrapper checks out the pinned MIT-licensed MaxLiebe/wii-gamepad-adapter and its pinned Bluepad32/WiimoteAnything submodules, validates every source patch anchor, applies the Pro changes, runs upstream protocol tests and our Pro packet tests, and invokes ESP-IDF for the original ESP32. Use `--prepare-only` to run host protocol tests without building ESP-IDF. It never flashes a device.

For a fallback, use `--profile classic --workdir /tmp/ogx-wii-classic` to build the unmodified adapter, which emulates a Wii Remote plus Classic Controller. This is NOT a Wii U Pro Controller; game support differs. A Wii U Aroma plugin can translate Classic to Pro for some titles: https://github.com/jgardia96/classic-con-wiiu .

## Native implementation

- Single original ESP32 (WROOM/WROVER), Bluetooth input and Bluetooth output sharing one BTstack. No second radio required in the design. S3/C3 cannot do Classic output.
- Advertises Nintendo RVL-CNT-01-UC, PID 0330, class 000508; extension ID A4200120.
- Encodes 11-byte extension reports: LX/RX/LY/RY, 12-bit axes centered at 0x800; all 17 active-low buttons including stick clicks. 0x400–0xc00 is a provisional nominal axis range. Fixed full battery byte, digital trigger threshold 50%, Nintendo face positions. Reuses upstream connection management, rumble and player LEDs.
- Classic Wii Remote core buttons suppressed; controller identity fixed at boot. Does not use the existing RP2040 I2C/OLED menu or OGX profile storage. Restore the original ESP32 firmware for normal hybrid use.
- Unknowns: genuine Pro HID descriptor/SDP fields beyond name/PID/class, console recognition and initial report-mode negotiation, Pro-specific register reads/encryption/EEPROM behavior (currently inherits the remote's EEPROM implementation), latency, pairing persistence and RF stability. If console requests a short report mode, the current generic remote code cannot send all 11 Pro bytes. Do not label this a release until real Wii U testing.

## Three review passes

1. Architecture: inspected OGX ESP32 Bluepad32-to-I2C path and RP2040 USB outputs. Reusing the USB GameCube output cannot provide native Pro. Separate ESP32 app avoids a second Bluetooth stack fighting over HID channels and protects existing modes.
2. Protocol: compared documented Pro identity, extension identifier, stick order/center, active-low masks, thumb clicks and digital triggers against the WiiUBrew reference and Linux decoder. Widened axis storage and avoided overlapping 11-byte register/stream buffers. Reused upstream crypto handling; still needs console traces.
3. Workarounds and regressions: pinned external commits, checked every patch anchor before writing, retained an unmodified Classic build option, and included host protocol regression tests for neutral, pressed, extension ID, report modes and clamping. Existing firmware is unchanged. No physical pairing or ESP-IDF build has been verified at authoring time.

## Hardware acceptance

Backup original ESP32 flash and RP2040 UF2. Flash only the experimental ESP32 image via ESP-IDF, pair one gamepad first, then press Wii U SYNC. On the board, BOOT short press requests sync; long press clears stored pairings (see upstream instructions). Avoid erasing keys unless necessary. Confirm Pro icon in Wii U menu (not Wiimote), all buttons/axes including L3/R3, a title supporting Pro, rumble, reconnect after game launch, input loss releases all controls, and cold boot. Capture serial output if pairing fails; never publish Bluetooth link keys. Restore the original firmware if it fails.

## Immediate modded-console alternatives

- Existing OGX PS3/PS4-style USB output plus HID to VPAD (Aroma port is WIP; verify title and mapping). https://github.com/Sb-Bot-s/hid_to_vpad
- Bloopair supports many physical Bluetooth controllers directly on Aroma/Tiramisu; may eliminate the adapter for Wii U, but does not add native stock-console support. https://github.com/GaryOderNichts/Bloopair

References: https://wiiubrew.org/wiki/Wii_U_Pro_Controller ; https://github.com/MaxLiebe/wii-gamepad-adapter/tree/18d633debcbabc4f744899a4af5f342060f72f5e ; https://github.com/MaxLiebe/wiimote-anything/tree/a4af1d16869be9da08a9ed5081e3ffabd2511f41 ; https://github.com/torvalds/linux/blob/master/drivers/hid/hid-wiimote-modules.c .
