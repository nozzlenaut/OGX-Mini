#include "Board/Config.h"
#include "OGXMini/Board/ESP32_Bluepad32_I2C.h"
#if (OGXM_BOARD == ESP32_BLUEPAD32_I2C)

#include <cstring>
#include <atomic>
#include <pico/multicore.h>
#include <pico/i2c_slave.h>
#include <hardware/gpio.h>
#include <hardware/i2c.h>

#include "tusb.h"
#include "bsp/board_api.h"

#include "USBDevice/DeviceManager.h"
#include "UserSettings/UserSettings.h"
#include "Board/board_api.h"
#include "Board/esp32_api.h"
#include "Gamepad/Gamepad.h"
#include "Gamepad/I2CWirePad.h"
#include "TaskQueue/TaskQueue.h"
#if defined(CONFIG_OGXM_HYBRID_OLED)
#include "HybridOLED/HybridOLED.h"
#endif
#if defined(CONFIG_OGXM_HYBRID_OLED) || defined(CONFIG_OGXM_LILYGO_T3_ZERO)
#include "HybridOLED/WirelessHotkeys.h"
#endif
#if defined(OGXM_PS4_LOCAL_AUTH)
#include "USBDevice/DeviceDriver/PS4/LocalAuth.h"
// Separate SRAM stack for RSA; scratch X is only 4 KiB on RP2040.
alignas(8) static uint32_t auth_worker_stack[4096];
#endif

enum class PacketID : uint8_t { 
    UNKNOWN = 0, 
    SET_PAD, 
    GET_PAD, 
    SET_DRIVER 
};

#pragma pack(push, 1)
struct PacketIn {
    uint8_t             packet_len{sizeof(PacketIn)};
    PacketID            packet_id{PacketID::SET_PAD};
    uint8_t             index{0};
    DeviceDriverType    device_type{DeviceDriverType::NONE};
    I2CWirePadIn        pad_in{};
    uint8_t             reserved[5]{0};
};
static_assert(sizeof(PacketIn) == 32, "i2c_driver_esp::PacketIn size mismatch");

struct PacketOut {
    uint8_t         packet_len{sizeof(PacketOut)};
    PacketID        packet_id{PacketID::GET_PAD};
    uint8_t         index{0};
    Gamepad::PadOut pad_out{Gamepad::PadOut()};
    uint8_t         reserved[3]{0};
};
static_assert(sizeof(PacketOut) == 8, "i2c_driver_esp::PacketOut size mismatch");
#pragma pack(pop)

constexpr size_t  MAX_BUFFER_SIZE = std::max(sizeof(PacketOut), sizeof(PacketIn));
constexpr uint8_t I2C_ADDR = 0x01;

static Gamepad _gamepads[MAX_GAMEPADS];
static bool _uart_bridge_mode = false;
#if defined(CONFIG_OGXM_LILYGO_T3_ZERO)
#include "../../../../Common/LilyGoModeStatus.h"
// Set once at boot after the USB device driver has actually been initialized.
static std::atomic<uint8_t> active_output_mode{0};
static_assert(I2C_SDA_PIN == 6 && I2C_SCL_PIN == 7 && ESP_RST_PIN == 8,
              "LilyGO original prototype pinout");
// First legacy SET_DRIVER report is a startup snapshot, not a request.
// Accept subsequent changes (e.g. the ESP32 BLE Web App), never repeat
// stale reports after a RP2040-owned hotkey or USB configuration reboot.
static std::atomic<uint8_t> legacy_mode{0};
static std::atomic<uint8_t> requested_mode{0};
// Core0 publishes only fresh host feedback; the I2C interrupt reads it
// without taking the gamepad mutex or accessing stale output state.
static std::atomic<uint32_t> wireless_rumble{0};
static uint32_t rumble_updated_ms=0;
static constexpr uint32_t RUMBLE_TIMEOUT_MS=1500;
static void service_wireless_rumble() {
    const uint32_t now=board_api::ms_since_boot();
    if (_gamepads[0].new_pad_out()) {
        const auto out=_gamepads[0].get_pad_out();
        rumble_updated_ms=now;
        wireless_rumble.store(uint32_t(out.rumble_l) | (uint32_t(out.rumble_r)<<8), std::memory_order_release);
    }
    if (!tud_mounted() || tud_suspended() || uint32_t(now-rumble_updated_ms)>=RUMBLE_TIMEOUT_MS) {
        wireless_rumble.store(0,std::memory_order_release);
    }
}
#endif

static inline void slave_handler(i2c_inst_t *i2c, i2c_slave_event_t event) {
    static size_t count = 0;
    static PacketIn packet_in;
    static PacketOut packet_out;
    static DeviceDriverType current_device_type = 
        UserSettings::get_instance().get_current_driver();

    switch (event) {
        case I2C_SLAVE_RECEIVE:
            {
                const uint8_t byte = i2c_read_byte_raw(i2c);
                if (count < sizeof(PacketIn)) reinterpret_cast<uint8_t*>(&packet_in)[count] = byte;
                if (count <= sizeof(PacketIn)) ++count;
            }
            break;
        case I2C_SLAVE_FINISH:
            if (count == 0) {
                break;
            }
#if defined(CONFIG_OGXM_LILYGO_T3_ZERO)
            if (count != sizeof(PacketIn) || packet_in.packet_len != sizeof(PacketIn)) {
                count = 0;
                break;
            }
#endif
            switch (packet_in.packet_id) {
                case PacketID::SET_PAD:
#if defined(CONFIG_OGXM_HYBRID_OLED)
                    if (count == sizeof(PacketIn) && packet_in.packet_len == sizeof(PacketIn))
                        hybrid_oled::note_esp_packet();
#endif
                    if (packet_in.index < MAX_GAMEPADS) {
                        _gamepads[packet_in.index].set_pad_in(i2c_pad_from_wire(packet_in.pad_in));
                    }
                    break;
                case PacketID::SET_DRIVER:
#if defined(CONFIG_OGXM_LILYGO_T3_ZERO)
                    {
                        const uint8_t next = static_cast<uint8_t>(packet_in.device_type);
                        if (next) {
                            const uint8_t previous = legacy_mode.exchange(next);
                            if (previous && previous != next) requested_mode.store(next);
                        }
                    }
                    break;
#elif defined(CONFIG_OGXM_HYBRID_OLED)
                    // Wireless OLED build: the RP2040 is the authoritative mode owner.
                    // Existing ESP32 images have two problems: WEBAPP is excluded from
                    // their allowed-mode list, and periodic SET_DRIVER packets can undo
                    // a successful RP2040 OLED or gamepad mode selection. Ignore the
                    // old ESP32's mode reports, but continue accepting gamepad packets.
                    break;
#else
                    if (packet_in.device_type != DeviceDriverType::NONE &&
                        packet_in.device_type != current_device_type) {
                        OGXM_LOG("I2C: Driver change detected.\n");
                        //Any writes to flash should be done on Core0
                        TaskQueue::Core0::queue_delayed_task(
                            TaskQueue::Core0::get_new_task_id(), 1000, false, 
                            [new_device_type = packet_in.device_type] { 
                                UserSettings::get_instance().store_driver_type(new_device_type);
                            }
                        );
                    }
                    break;
#endif
                default:
                    break;
            }
            count = 0;
            break;
        case I2C_SLAVE_REQUEST:
#if defined(CONFIG_OGXM_LILYGO_T3_ZERO)
            // Restored feedback on the corrected GP6/7 bus. Core0 expires
            // stale commands, while the legacy ESP32 plays 200 ms pulses.
            packet_out.index = 0;
            // Keep the legacy rumble bytes and packet length intact.
            lilygo_status::encode(packet_out.reserved, active_output_mode.load(std::memory_order_acquire));
            {
                const uint32_t value=wireless_rumble.load(std::memory_order_acquire);
                packet_out.pad_out.rumble_l=static_cast<uint8_t>(value);
                packet_out.pad_out.rumble_r=static_cast<uint8_t>(value>>8);
            }
#else
            if (packet_in.index < MAX_GAMEPADS) {
                packet_out.index = packet_in.index;
                packet_out.pad_out = _gamepads[packet_in.index].get_pad_out();
#if defined(CONFIG_OGXM_HYBRID_OLED)
                // Temporary safety: suppress feedback until we resolve the
                // reported stuck-rumble problem with the wireless Xbox pad.
                // Older ESP32 Bluepad32 builds repeat nonzero rumble every
                // feedback poll; a latched RP2040 value can run indefinitely.
                packet_out.pad_out.rumble_l = 0;
                packet_out.pad_out.rumble_r = 0;
#endif
            }
#endif
            i2c_write_raw_blocking( i2c, 
                                    reinterpret_cast<const uint8_t*>(&packet_out), 
                                    packet_out.packet_len);
            break;
        default:
            break;
    }
}

#if defined(CONFIG_OGXM_HYBRID_OLED) || defined(CONFIG_OGXM_LILYGO_T3_ZERO)
static void poll_wireless_mode_keys() {
    // Core0 reads the *latest* wireless pad, not the FIFO. USB's device
    // driver may already have consumed most samples from the FIFO.
    // Compare actual elapsed milliseconds rather than relying on task alarms.
    static hybrid_oled::hotkeys::Hold held;
    const Gamepad::PadIn pad = _gamepads[0].peek_latest_pad_in();
#if defined(CONFIG_OGXM_HYBRID_OLED)
    hybrid_oled::note_wireless_buttons(pad.buttons, pad.dpad);
#endif
    uint8_t new_mode = held.update(pad.buttons, pad.dpad,
                                  board_api::ms_since_boot());
#if defined(CONFIG_OGXM_LILYGO_T3_ZERO)
    const uint8_t legacy_request = requested_mode.exchange(0);
    if (!new_mode) new_mode = legacy_request;
#endif
    if (!new_mode) return;
    UserSettings& settings=UserSettings::get_instance();
    const auto driver=static_cast<DeviceDriverType>(new_mode);
    if(settings.is_valid_driver(driver) &&
       driver!=settings.get_current_driver()) {
        // Saves and reboots, where the USB host sees the new descriptor.
        settings.store_driver_type(driver);
    }
}
#endif

static void core1_task() {
    i2c_init(I2C_PORT, I2C_BAUDRATE);

    gpio_init(I2C_SDA_PIN);
    gpio_init(I2C_SCL_PIN);
    gpio_set_function(I2C_SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(I2C_SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(I2C_SDA_PIN);
    gpio_pull_up(I2C_SCL_PIN);

    i2c_slave_init(I2C_PORT, I2C_ADDR, &slave_handler);

    OGXM_LOG("I2C Driver initialized\n");

    while (true) {
#if defined(OGXM_PS4_LOCAL_AUTH)
        PS4LocalAuth::worker();
#endif
        tight_loop_contents();
    }
}

void run_uart_bridge() {
    esp32_api::enter_programming_mode();

    OGXM_LOG("Entering UART Bridge mode\n");

    //Runs UART Bridge task, doesn't return unless programming is complete
    DeviceManager::get_instance().get_driver()->process(0, _gamepads[0]); 

    OGXM_LOG("Exiting UART Bridge mode\n");

    board_api::usb::disconnect_all(); 
    UserSettings::get_instance().write_datetime();
    board_api::reboot();
}

bool update_needed(UserSettings& user_settings) {
#if defined(OGXM_RETAIL)
    return !user_settings.verify_datetime();
#endif
    return false;
}

void esp32_bp32_i2c::initialize() {
    board_api::init_board();
    esp32_api::init();

    UserSettings& user_settings = UserSettings::get_instance();
    user_settings.initialize_flash();

    //MODE_SEL_PIN is used to determine if UART bridge should be run
    _uart_bridge_mode = 
        (esp32_api::uart_bridge_mode() || update_needed(user_settings));

    DeviceDriverType driver_type = 
        _uart_bridge_mode ? 
            DeviceDriverType::UART_BRIDGE : user_settings.get_current_driver();

    DeviceManager::get_instance().initialize_driver(driver_type, _gamepads);
#if defined(CONFIG_OGXM_LILYGO_T3_ZERO)
    active_output_mode.store(static_cast<uint8_t>(driver_type), std::memory_order_release);
#endif
#if defined(CONFIG_OGXM_HYBRID_OLED)
    if (!_uart_bridge_mode) hybrid_oled::initialize(driver_type);
#endif
}

void esp32_bp32_i2c::run() {
    if (_uart_bridge_mode) {
        run_uart_bridge();
        return;
    }

    multicore_reset_core1();
    #if defined(OGXM_PS4_LOCAL_AUTH)
    if (PS4LocalAuth::available())
        multicore_launch_core1_with_stack(core1_task, auth_worker_stack, sizeof(auth_worker_stack));
    else
    #endif
        multicore_launch_core1(core1_task);

    esp32_api::reset();



    DeviceDriver* device_driver = DeviceManager::get_instance().get_driver();

    tud_init(BOARD_TUD_RHPORT);

    while (true) {
        TaskQueue::Core0::process_tasks();
#if defined(CONFIG_OGXM_HYBRID_OLED) || defined(CONFIG_OGXM_LILYGO_T3_ZERO)
        poll_wireless_mode_keys();
#endif
#if defined(CONFIG_OGXM_HYBRID_OLED)
        hybrid_oled::poll();
#endif

        for (uint8_t i = 0; i < MAX_GAMEPADS; ++i) {
            device_driver->process(i, _gamepads[i]);
            tud_task();
        }
#if defined(CONFIG_OGXM_LILYGO_T3_ZERO)
        service_wireless_rumble();
#endif
        sleep_ms(1);
    }
}

// #else // OGXM_BOARD == ESP32_BLUEPAD32_I2C

// void esp32_bp32_i2c::initialize() {}
// void esp32_bp32_i2c::run() {}

#endif // OGXM_BOARD == ESP32_BLUEPAD32_I2C
