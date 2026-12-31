// =============================================================================
// EH3D-NODE-BUNGARD - main/vfd_modbus.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-BUNGARD - the spindle drive on the RS-485 line. Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
//
// The rules and the frames are core/vfd_huanyang.hpp (tested on a computer with a simulated drive); this file only owns the UART and the task. The transceiver's driver-enable is the RTS
// pin of the UART in the half-duplex RS-485 mode of the driver, so the chip switches it around every byte it sends. Nothing here has run on a board and the frames are not confirmed
// against the manual of the HY02D223B (see the header of the core file).
#include "vfd_modbus.hpp"

#include <memory>
#include <mutex>
#include <new>

extern "C" {
#include "driver/uart.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
}

#include "core/node_wiring.hpp"
#include "node_guard.hpp"

namespace eh3d {
namespace {
constexpr char kTag[] = "eh3d-vfd";
constexpr uart_port_t kPort = UART_NUM_2;

class LinePort final : public bungard::vfd::Port {
 public:
  void write(const std::uint8_t* data, std::size_t n) override {
    uart_flush_input(kPort);   // what is left of an earlier answer is not the answer to this frame
    uart_write_bytes(kPort, reinterpret_cast<const char*>(data), n);
  }
  std::size_t read(std::uint8_t* out, std::size_t room) override {
    const int got = uart_read_bytes(kPort, out, room, 0);
    return got > 0 ? static_cast<std::size_t>(got) : 0;
  }
};

LinePort g_line;
std::unique_ptr<bungard::vfd::Controller> g_controller;
std::mutex g_lock;
bool g_fault = false;
bool g_running = false;  // the task that talks to the drive was started
bool g_wanted = false;   // the settings name a drive on the line, whether or not it could be started

void vfd_task(void*) {
  for (;;) {
    nodeguard::beat("eh3d-vfd");
    {
      std::lock_guard<std::mutex> guard(g_lock);
      g_controller->tick(static_cast<std::uint32_t>(esp_timer_get_time() / 1000));
      const bool fault = g_controller->fault();
      if (fault && !g_fault) ESP_LOGE(kTag, "the spindle drive does not answer on the RS-485 line: the spindle is NOT known to be stopped");
      if (!fault && g_fault) ESP_LOGI(kTag, "the spindle drive answers again");
      g_fault = fault;
    }
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}
}  // namespace

bool vfd_start(const config::MachineSettings& machine) {
  g_wanted = true;
  uart_config_t cfg{};
  cfg.baud_rate = machine.rs485.baud;
  cfg.data_bits = UART_DATA_8_BITS;
  cfg.parity = UART_PARITY_DISABLE;
  cfg.stop_bits = UART_STOP_BITS_1;
  cfg.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
  cfg.source_clk = UART_SCLK_DEFAULT;
  if (uart_driver_install(kPort, 256, 0, 0, nullptr, 0) != ESP_OK) { ESP_LOGE(kTag, "the UART driver of the RS-485 line could not be installed"); return false; }
  if (uart_param_config(kPort, &cfg) != ESP_OK) { ESP_LOGE(kTag, "the RS-485 line could not be set up"); return false; }
  if (uart_set_pin(kPort, machine.rs485.tx, machine.rs485.rx, machine.rs485.de, UART_PIN_NO_CHANGE) != ESP_OK) { ESP_LOGE(kTag, "the pins of the RS-485 line were refused"); return false; }
  if (uart_set_mode(kPort, UART_MODE_RS485_HALF_DUPLEX) != ESP_OK) { ESP_LOGE(kTag, "the half-duplex RS-485 mode could not be set"); return false; }
  g_controller.reset(new (std::nothrow) bungard::vfd::Controller(bungard::vfd_from(machine), g_line));
  if (!g_controller) return false;
  nodeguard::expect_task("eh3d-vfd");
  if (xTaskCreate(vfd_task, "eh3d-vfd", 3072, nullptr, 4, nullptr) != pdPASS) return false;
  {
    std::lock_guard<std::mutex> guard(g_lock);
    g_running = true;
  }
  ESP_LOGI(kTag, "spindle drive on the RS-485 line: slave %d, %d baud, TX %d RX %d DE %d", machine.vfd.slave, machine.rs485.baud, machine.rs485.tx, machine.rs485.rx, machine.rs485.de);
  return true;
}

void vfd_command(std::uint32_t rpm, bool reverse) {
  std::lock_guard<std::mutex> guard(g_lock);
  if (g_controller) g_controller->command(rpm, reverse);
}

bool vfd_fault() {
  std::lock_guard<std::mutex> guard(g_lock);
  return g_fault || (g_wanted && !g_running);   // a drive that could not be started is not known to be stopped either
}

bool vfd_stopped() {
  std::lock_guard<std::mutex> guard(g_lock);
  if (!g_wanted) return true;
  return g_controller && g_controller->stopped();
}

}  // namespace eh3d
