// =============================================================================
// EH3D-NODE-BUNGARD - main/estop.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-BUNGARD - the physical emergency-stop input. Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
//
// The rules (a press counts at the first reading, a release only after it has lasted, the node starts as if the stop were pressed until the pin has been seen released) are
// core/estop_input.hpp, tested on a computer. This file reads the pin and hands the level in. Nothing here has run on a board.
#include "estop.hpp"

#include <atomic>

extern "C" {
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
}

#include "central_uart.hpp"
#include "core/node_wiring.hpp"
#include "link_server.hpp"
#include "node_guard.hpp"
#include "spindle.hpp"

namespace eh3d {
namespace {
constexpr char kTag[] = "eh3d-estop";
std::atomic<bool> g_pressed{false};
int g_pin = -1;
bungard::EstopSettings g_settings;

void estop_task(void*) {
  bungard::EstopInput input(g_settings);
  bool was_pressed = true;   // the input starts pressed until the pin has been seen released
  for (;;) {
    nodeguard::beat("eh3d-estop");
    const bool level_high = gpio_get_level(static_cast<gpio_num_t>(g_pin)) != 0;
    const bool pressed = input.update(level_high, static_cast<std::uint32_t>(esp_timer_get_time() / 1000));
    if (pressed && !was_pressed) {
      // The first thing, with no wait for the link's task (which may be held up in a send to a program that no longer reads, for up to a second): the link is told first, so that nothing more
      // is queued, then the queue is emptied, the drivers are told off and the spindle goes to zero, all from this task.
      g_pressed = true;
      link_set_estop(true);
      flush_queue();
      send_drivers_off();
      spindle_set(0, false);
      ESP_LOGW(kTag, "the emergency stop is pressed: the queue is emptied, the drivers and the spindle are off and the machine is stopped");
    }
    if (!pressed && was_pressed) ESP_LOGI(kTag, "the emergency stop is released (the program must arm the machine again)");
    was_pressed = pressed;
    g_pressed = pressed;
    link_set_estop(pressed);
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}
}  // namespace

bool estop_start(const config::EstopSetting& setting) {
  g_settings = bungard::estop_from(setting);
  g_pressed = false;
  if (!g_settings.enabled) {
    if (!setting.enabled) return true;    // off: no pin is looked at and the node is not held stopped by a floating one
    g_pressed = true;                     // asked for, but with no pin to read: a doubtful state is a stop
    link_set_estop(true);
    ESP_LOGE(kTag, "the emergency stop is on with no pin: the machine is held stopped");
    return false;
  }
  g_pressed = true;   // pressed until the first readings say otherwise, and it stays so if the pin or the task cannot be set up
  link_set_estop(true);
  g_pin = setting.pin;
  gpio_config_t cfg{};
  cfg.pin_bit_mask = 1ULL << g_pin;
  cfg.mode = GPIO_MODE_INPUT;
  cfg.pull_up_en = GPIO_PULLUP_ENABLE;   // the loop of the button pulls it to ground; an opened loop or a broken wire reads high
  if (gpio_config(&cfg) != ESP_OK) { ESP_LOGE(kTag, "the pin of the emergency stop could not be set up"); return false; }
  nodeguard::expect_task("eh3d-estop");
  if (xTaskCreate(estop_task, "eh3d-estop", 4096, nullptr, 6, nullptr) != pdPASS) return false;
  ESP_LOGI(kTag, "emergency-stop input on GPIO %d (%s)", g_pin, setting.active_low ? "low = pressed" : "high = pressed");
  return true;
}

bool estop_pressed() { return g_pressed.load(); }

}  // namespace eh3d
