// =============================================================================
// EH3D-NODE-BUNGARD - main/app_main.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
/*
 * EH3D-NODE-BUNGARD - ESP32-S3 node in the box of a Bungard CCD drilling and routing machine (a Waveshare ESP32-S3-ETH on its cable, or an ESP32-S3-WROOM-1 N16R8 on Wi-Fi): a thin
 * network pipe to the RS-232 control unit. A program on the network sends the bytes of a move over a framed TCP link and the node sends them out of its UART at the line's own pace.
 * Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
 *
 * The hardware-independent core under core/ (the frames of the link, the queue, the rules of a control session, the settings) is built and tested on a computer (tests/); the files beside
 * this one are built with ESP-IDF (the build script of the project does it). None of it has run on a board yet, and nothing has been connected to a machine.
 *
 * What a node is, in one paragraph: everything that differs from node to node (its identity, its Wi-Fi, the pins, the access token of the control link, the spindle) is one settings
 * document in flash, edited from the node's own web panel, so the same firmware image serves every node and no password or token is compiled in. A node with no user yet is in
 * setup: it opens the network "EH3D-SETUP-xxxxxx" and shows a setup code on its USB console. The firmware can be replaced from the panel; a new image that does not come up is rolled
 * back by the boot loader.
 */
#include <cstdint>
#include <cstdio>
#include <cstring>
extern "C" {
#include "driver/gpio.h"
#include "esp_app_desc.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"
}
#include "central_uart.hpp"
#include "clock_sync.hpp"
#include "core/board.hpp"
#include "core/factory_button.hpp"
#include "estop.hpp"
#include "core/netplan.hpp"
#include "core/node_wiring.hpp"
#include "improv_serial.hpp"
#include "lamps.hpp"
#include "link_server.hpp"
#include "log_buffer.hpp"
#include "network.hpp"
#include "node_guard.hpp"
#include "node_store.hpp"
#include "psram_mem.hpp"
#include "spindle.hpp"
#include "vfd_modbus.hpp"
#include "web_server.hpp"

namespace {
constexpr char kTag[] = "eh3d-node";

// Set when the emergency-stop input of the settings did not start: a new image with this is not confirmed.
bool g_stop_input_failed = false;

// While the node has no user, says every 15 seconds how to set it up. The code appears only here, on the USB console: it is printed, not logged, because the panel shows the log.
void setup_reminder_task(void*) {
  for (;;) {
    if (!eh3d::store::users_empty()) vTaskDelete(nullptr);
    const eh3d::network::Status n = eh3d::network::status();
    if (eh3d::board::kHasWifi) {
      ESP_LOGW(kTag, "SETUP: this node has no user yet. Join the Wi-Fi \"%s\", open http://192.168.4.1/ and enter the setup code shown on the USB console", n.ap_ssid.empty() ? "EH3D-SETUP-..." : n.ap_ssid.c_str());
    } else {
      // a chip with no radio has no setup network: the node is reached by its cable
      ESP_LOGW(kTag, "SETUP: this node has no user yet. Open http://%s/ from a computer on the same cable network and enter the setup code shown on the USB console", n.ip.empty() ? "<the address the router gave the node>" : n.ip.c_str());
    }
    std::printf("SETUP: setup code %s\n", eh3d::store::setup_code().c_str());
    vTaskDelay(pdMS_TO_TICKS(15000));
  }
}

// Holding the erase button (CONFIG_EH3D_FACTORY_RESET_GPIO: the BOOT button, GPIO 0, on the ESP32-S3 boards; none on the ESP32-P4 board until a pin is chosen) for 8 seconds in the first
// 30 after power-up erases the settings and the users: the node is back in setup. (Not offered when the operator gave that pin to the machine: core/factory_button.hpp.)
[[maybe_unused]] void boot_button_task(void* argument) {
  const gpio_num_t button = static_cast<gpio_num_t>(reinterpret_cast<std::intptr_t>(argument));
  gpio_config_t io{};
  io.pin_bit_mask = 1ULL << button;
  io.mode = GPIO_MODE_INPUT;
  io.pull_up_en = GPIO_PULLUP_ENABLE;
  gpio_config(&io);
  eh3d::factory_button::HoldTimer timer;
  while (!timer.window_over()) {
    if (timer.feed(gpio_get_level(button) == 0)) {
      ESP_LOGW(kTag, "the erase button (GPIO %d) held for 8 s: erasing the settings and the users", static_cast<int>(button));
      eh3d::store::factory_reset();
      eh3d::network::disconnect_before_restart();
      esp_restart();
    }
    vTaskDelay(pdMS_TO_TICKS(eh3d::factory_button::kPollMs));
  }
  vTaskDelete(nullptr);
}

// A freshly installed firmware is on probation: once the panel is up and has stayed up for a while, it is confirmed; if the panel could not start, the
// boot loader is told to go back to the previous image now.
// What a new image must have started before it is confirmed (core/node_guard.hpp): the panel and the three parts that drive the machine.
constexpr std::uint32_t kRequiredSubsystems = eh3d::nodeguard::kSubPanel | eh3d::nodeguard::kSubControlLink | eh3d::nodeguard::kSubSpindle | eh3d::nodeguard::kSubUart;

void confirm_firmware_task(void* argument) {
  const bool panel_ok = argument != nullptr;
  const esp_partition_t* running = esp_ota_get_running_partition();
  esp_ota_img_states_t state;
  if (esp_ota_get_state_partition(running, &state) == ESP_OK && state == ESP_OTA_IMG_PENDING_VERIFY) {
    if (!panel_ok) {
      ESP_LOGE(kTag, "the new firmware could not start its panel: going back to the previous one");
      esp_ota_mark_app_invalid_rollback_and_reboot();
    }
    vTaskDelay(pdMS_TO_TICKS(30000));
    // The subsystems that drive the machine must be up as well: an image whose spindle output, control line or control link did not start would be confirmed with a machine it cannot drive, and
    // the previous image (which did start them) is the better one to stay on.
    const std::uint32_t missing = eh3d::nodeguard::missing_subsystems(kRequiredSubsystems, eh3d::nodeguard::subsystems_up());
    if (missing != 0) {
      ESP_LOGE(kTag, "the new firmware did not start %s: going back to the previous one", eh3d::nodeguard::subsystem_text(missing).c_str());
      esp_ota_mark_app_invalid_rollback_and_reboot();
    }
    // A panel that is up is not enough: a node that cannot be reached (no address from the network, no access point of its own) would stay that way and need a cable to be rescued. The image
    // is confirmed once the node can be reached, and goes back to the previous one when five minutes pass without. The rescue access point does not count, and neither does an image whose
    // stop input did not start.
    if (g_stop_input_failed) {
      ESP_LOGE(kTag, "the new firmware did not start the emergency-stop input: going back to the previous one");
      esp_ota_mark_app_invalid_rollback_and_reboot();
    }
    bool reachable = false;
    for (int waited = 0; waited < 300 && !reachable; waited += 5) {
      const eh3d::network::Status link = eh3d::network::status();
      reachable = eh3d::bungard::image_is_reachable(link.has_ip, link.ap_active, link.ap_rescue);
      if (!reachable) vTaskDelay(pdMS_TO_TICKS(5000));
    }
    if (!reachable) {
      ESP_LOGE(kTag, "the new firmware could not be reached on any network: going back to the previous one");
      esp_ota_mark_app_invalid_rollback_and_reboot();
    }
    esp_ota_mark_app_valid_cancel_rollback();
    ESP_LOGI(kTag, "the new firmware is confirmed");
  }
  vTaskDelete(nullptr);
}
}  // namespace

extern "C" void app_main() {
  eh3d::logbuf::start();
  eh3d::memory::install_tls_allocator();   // TLS memory: the external RAM, and the internal one where a board has none
  eh3d::memory::start_monitor();           // the log says the state of the memory every minute
  eh3d::store::init();
  ESP_ERROR_CHECK(esp_event_loop_create_default());
  const eh3d::config::Settings settings = eh3d::store::settings();
  const bool setup = eh3d::store::users_empty();
  ESP_LOGI(kTag, "EH3D-NODE-BUNGARD %s, firmware %s, MAC tail %s%s", settings.node_id.c_str(), esp_app_get_description()->version, eh3d::store::mac_tail().c_str(), setup ? ", NOT SET UP YET" : "");
  if (eh3d::store::settings_are_stored()) {
    const eh3d::config::Problems problems = eh3d::config::validate(settings);
    for (const eh3d::config::Problem& problem : problems) ESP_LOGE(kTag, "settings problem: %s (%s)", problem.path.c_str(), problem.code.c_str());
  }

  // The machine's outputs first: spindle and DTR are off from the first moment, whatever the network does. The pins and the rest are the settings' (machine.*).
  const eh3d::config::MachineSettings& machine = settings.machine;
  const bool pins_on = machine.pinout.enabled;
  if (pins_on) {
    eh3d::lamps_start(machine.lamps);
    eh3d::nodeguard::subsystem_up(eh3d::nodeguard::kSubLamps);
    bool spindle_ok = eh3d::spindle_start(machine.spindle);
    if (spindle_ok && machine.spindle.max_rpm > 0 && machine.spindle.drive == eh3d::config::SpindleDrive::kModbus) spindle_ok = eh3d::vfd_start(machine);   // the drive on the RS-485 line
    if (!spindle_ok) {
      eh3d::spindle_unavailable();   // run orders are refused (no spindle output) and, with a drive on the line, the status says it is silent
      ESP_LOGE(kTag, "the spindle output did not start");
    } else eh3d::nodeguard::subsystem_up(eh3d::nodeguard::kSubSpindle);
  } else {
    // nothing is driven: these parts are as the settings ask, so a new image is not taken back for not starting them
    ESP_LOGW(kTag, "the pins of the machine are off (machine.pinout.enabled): no line, lamp or spindle output is used");
    eh3d::nodeguard::subsystem_up(eh3d::nodeguard::kSubLamps);
    eh3d::nodeguard::subsystem_up(eh3d::nodeguard::kSubSpindle);
    eh3d::nodeguard::subsystem_up(eh3d::nodeguard::kSubUart);
  }
  if (!eh3d::estop_start(machine.estop)) {
    g_stop_input_failed = true;
    ESP_LOGE(kTag, "the emergency-stop input did not start");
  }
  for (const eh3d::config::Problem& warning : eh3d::config::machine_warnings(machine)) ESP_LOGW(kTag, "pin warning: %s (%s)", warning.path.c_str(), warning.code.c_str());
  if (pins_on) {
    if (!eh3d::uart_start(machine.uart, machine.stop, static_cast<std::size_t>(machine.link.queue_bytes))) ESP_LOGE(kTag, "the control unit line did not start");
    else eh3d::nodeguard::subsystem_up(eh3d::nodeguard::kSubUart);
  }

  const eh3d::netplan::Plan plan = eh3d::netplan::plan_network(settings, setup, eh3d::store::setup_code(), eh3d::store::mac_tail(), eh3d::store::mac_sum());
  const bool network_ok = eh3d::network::start(settings, plan);
  if (!plan.ap.enabled) {
    // Without an address for 90 s in a row (no cable, no Wi-Fi it can join, a network part that did not start), at the start or later, the node would be unreachable: it opens the set-up access point again.
    eh3d::network::arm_rescue(eh3d::netplan::plan_network(settings, true, eh3d::store::setup_code(), eh3d::store::mac_tail(), eh3d::store::mac_sum()), 90);
  }
  if (!network_ok) ESP_LOGE(kTag, "the network could not be started: the node stays local");
  else eh3d::nodeguard::subsystem_up(eh3d::nodeguard::kSubNetwork);
  eh3d::clocksync::start(settings);
  eh3d::improv_serial::start();   // Improv Wi-Fi over the USB cable (ESP Web Tools)
  if (!eh3d::link_start(machine.link)) ESP_LOGE(kTag, "the control link did not start");
  else eh3d::nodeguard::subsystem_up(eh3d::nodeguard::kSubControlLink);
  const bool panel_ok = network_ok && eh3d::web::start(settings);
  if (panel_ok) eh3d::nodeguard::subsystem_up(eh3d::nodeguard::kSubPanel);

  // A periodic, unconditional restart the panel can turn on (0: never) - a board left running for weeks without anyone touching it. It waits while the machine is armed.
  if (settings.auto_restart_hours > 0) eh3d::web::restart_after(static_cast<unsigned>(settings.auto_restart_hours) * 3600u * 1000u);

  if (setup) xTaskCreate(setup_reminder_task, "setup-hint", 3072, nullptr, 2, nullptr);
#if CONFIG_EH3D_BOOT_FACTORY_RESET
  {
    // the pin of the erase button is a setting of the build: -1 (none) on the ESP32-P4 board, whose BOOT button is a pin of the Ethernet bus (docs/NOT_YET.md)
    const int machine_pins[] = {machine.uart.tx, machine.uart.rx, machine.uart.dtr, machine.uart.dcd, machine.uart.ri, machine.uart.cts, machine.uart.dsr, machine.lamps.home_x, machine.lamps.home_y,
                                machine.lamps.home_z, machine.lamps.enable, machine.lamps.tool, machine.spindle.pwm_pin, machine.spindle.fwd_pin, machine.spindle.rev_pin, machine.estop.pin, machine.rs485.tx, machine.rs485.rx, machine.rs485.de};
    const int button_pin = eh3d::factory_button::usable_pin(CONFIG_EH3D_FACTORY_RESET_GPIO, eh3d::board::kLastGpio, machine_pins, sizeof machine_pins / sizeof machine_pins[0]);
    if (button_pin != eh3d::factory_button::kNoPin) xTaskCreate(boot_button_task, "boot-button", 3072, reinterpret_cast<void*>(static_cast<std::intptr_t>(button_pin)), 2, nullptr);
  }
#endif
  xTaskCreate(confirm_firmware_task, "confirm", 3072, panel_ok ? reinterpret_cast<void*>(1) : nullptr, 2, nullptr);
}
