// =============================================================================
// EH3D-NODE-BUNGARD - main/central_uart.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-BUNGARD - the serial line to the control unit of the machine. Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
//
// The control unit is a stepper driver with no brain: it takes one byte per step, and the PC makes the timing. Here the
// timing is the line's own: the program on the network sends the bytes already spaced (a step byte followed by the filler
// bytes that make up the pause), and this file only keeps the UART fed. The UART's transmit FIFO is never allowed to run
// dry between two chunks of a move, and a stop empties the queue ahead of it.
#include "central_uart.hpp"

#include <algorithm>
#include <atomic>

extern "C" {
#include "sdkconfig.h"
#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "esp_system.h"
#include "hal/uart_ll.h"
#include "soc/soc_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
}

#include "core/byte_queue.hpp"
#include "core/node_config.hpp"
#include "core/session.hpp"
#include "node_guard.hpp"
#include "spindle.hpp"

namespace eh3d {
namespace {
constexpr char kTag[] = "eh3d-uart";
constexpr uart_port_t kPort = UART_NUM_1;
constexpr int kBaud = 38400;
constexpr std::size_t kChunk = 32;  // bytes taken from the queue at a time; after a stop, what is already in the 128-byte transmit FIFO of the chip still goes out (about 33 ms)

eh3d::bungard::ByteQueue* g_queue = nullptr;
SemaphoreHandle_t g_lock = nullptr;
SemaphoreHandle_t g_tx = nullptr;   // held by the writer from taking a chunk out of the queue until it is written, and by the stop around its 0xC0: the order on the line is the order of the decisions
std::atomic<std::uint32_t> g_sent{0};
TaskHandle_t g_writer = nullptr;

// The writer sleeps while there is nothing to send and is woken as soon as something is queued: looking at the queue once per tick would hold
// single bytes (one Z step each) back and then put them on the line back to back.
void wake_writer() {
  if (g_writer != nullptr) xTaskNotifyGive(g_writer);
}

// Two behaviours that change what goes out on the line, both off unless the build (Kconfig) or the settings (machine.stop) turn them on: neither has been run on a board.
#if CONFIG_EH3D_STOP_DROPS_TX_FIFO
constexpr bool kStopDropsTxFifo = true;
#else
constexpr bool kStopDropsTxFifo = false;
#endif
#if CONFIG_EH3D_SAFE_STATE_ON_RESTART
constexpr bool kSafeStateOnRestart = true;
#else
constexpr bool kSafeStateOnRestart = false;
#endif
config::StopSetting g_stop;   // what the node does: the build's options and the settings, taken once when the line starts
static_assert(eh3d::bungard::kTxFifoBytes >= SOC_UART_FIFO_LEN, "the latch must cover the whole transmit FIFO");

// the first latch of the control unit as the bytes sent leave it; touched only while g_tx is held
eh3d::bungard::SpindleLatch g_latch;   // built again in uart_start() when a stop empties the FIFO

class UartLine final : public eh3d::bungard::StopLine {
 public:
  // The byte that is being shifted out still goes; those waiting in the FIFO behind it do not.
  void drop_unsent() override { uart_ll_txfifo_rst(UART_LL_GET_HW(1)); }
  void write(std::uint8_t byte) override { uart_write_bytes(kPort, reinterpret_cast<const char*>(&byte), 1); }
};
UartLine g_line;

// Spindle commands that wait in the queue. `at` is how many bytes had been queued before the command (counted from the last time the queue was
// empty and idle), so the writer applies it just before it sends the byte with that number.
struct Event { std::uint32_t at; std::uint32_t rpm; bool reverse; };
constexpr std::size_t kMaxEvents = 64;
Event g_events[kMaxEvents];
std::size_t g_event_count = 0;
std::uint32_t g_enq_total = 0;   // bytes queued
std::uint32_t g_pop_total = 0;   // bytes taken out by the writer

// The pins and the polarity come from the settings (machine.uart) when the line starts.
config::UartSetting g_pins;

bool level_for(bool asserted) { return g_pins.rs232_inverted ? !asserted : asserted; }

void configure_input(int pin) {
  if (pin < 0) return;
  gpio_config_t cfg{};
  cfg.pin_bit_mask = 1ULL << pin;
  cfg.mode = GPIO_MODE_INPUT;
  cfg.pull_up_en = GPIO_PULLUP_DISABLE;
  cfg.pull_down_en = GPIO_PULLDOWN_DISABLE;
  gpio_config(&cfg);
}

bool read_input(int pin) { return pin >= 0 && (gpio_get_level(static_cast<gpio_num_t>(pin)) != 0) == level_for(true); }

void writer_task(void*) {
  std::uint8_t buf[kChunk];
  for (;;) {
    nodeguard::beat("eh3d-uart-tx");   // a writer that stops coming round is stuck on its lock: the guard tells it
    std::size_t n = 0;
    xSemaphoreTake(g_tx, portMAX_DELAY);
    xSemaphoreTake(g_lock, portMAX_DELAY);
    // the spindle commands whose turn has come go before the next byte; they are applied while the lock is held, so that a stop
    // (which flushes under the same lock and then sets the spindle to zero) can never be followed by an old command
    while (g_event_count > 0 && g_events[0].at <= g_pop_total) {
      spindle_set(g_events[0].rpm, g_events[0].reverse);
      for (std::size_t i = 1; i < g_event_count; ++i) g_events[i - 1] = g_events[i];
      --g_event_count;
    }
    // a chunk never crosses the next command
    std::size_t limit = kChunk;
    if (g_event_count > 0) limit = std::min<std::size_t>(limit, g_events[0].at - g_pop_total);
    n = g_queue->pop(buf, limit);
    g_pop_total += static_cast<std::uint32_t>(n);
    // idle: start counting from zero again, so the counters never wrap
    if (n == 0 && g_event_count == 0 && g_queue->size() == 0) { g_enq_total = 0; g_pop_total = 0; }
    xSemaphoreGive(g_lock);
    if (n > 0) {
      g_latch.sent(buf, n);   // before the write: a byte that fails half way may have arrived
      uart_write_bytes(kPort, reinterpret_cast<const char*>(buf), n);
      g_sent.fetch_add(static_cast<std::uint32_t>(n));
    }
    xSemaphoreGive(g_tx);
    // one tick at most with nothing to do, so that the guard still hears from this task
    if (n == 0) ulTaskNotifyTake(pdTRUE, 1);
  }
}
// Runs inside esp_restart() (not after a panic or a watchdog reset, which the 0xC0 at the start covers). The writer must not run again, so g_tx is taken and
// not given back; the waits are short, because a restart must not hang on a lock.
void safe_state_before_restart() {
  if (xSemaphoreTake(g_tx, pdMS_TO_TICKS(100)) != pdTRUE) ESP_LOGW(kTag, "restart: the line is busy, the stop is written over it");
  if (xSemaphoreTake(g_lock, pdMS_TO_TICKS(100)) == pdTRUE) {
    g_queue->clear();
    g_event_count = 0;
    xSemaphoreGive(g_lock);
  }
  eh3d::bungard::drivers_off(g_line, g_latch, g_stop.drop_tx_fifo);
  uart_wait_tx_done(kPort, pdMS_TO_TICKS(50));
  spindle_set(0, false);
  vTaskDelay(pdMS_TO_TICKS(100));   // time for the task of the drive on the RS-485 line to send its stop
}
}  // namespace

bool uart_start(const config::UartSetting& pins, const config::StopSetting& stop, std::size_t queue_bytes) {
  g_pins = pins;
  g_stop = config::effective_stop(stop, {kStopDropsTxFifo, kSafeStateOnRestart});
  g_latch = eh3d::bungard::SpindleLatch{g_stop.drop_tx_fifo ? eh3d::bungard::kTxFifoBytes : 0};
  g_queue = new eh3d::bungard::ByteQueue(queue_bytes);
  g_lock = xSemaphoreCreateMutex();
  g_tx = xSemaphoreCreateMutex();
  if (g_lock == nullptr || g_tx == nullptr) return false;

  uart_config_t cfg{};
  cfg.baud_rate = kBaud;
  cfg.data_bits = UART_DATA_8_BITS;
  cfg.parity = UART_PARITY_DISABLE;
  cfg.stop_bits = UART_STOP_BITS_1;
  cfg.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
  cfg.source_clk = UART_SCLK_DEFAULT;
  // No transmit ring: uart_write_bytes() returns when the bytes are in the FIFO, so the queue above stays the only buffer
  // and a stop really empties everything that is waiting.
  if (uart_driver_install(kPort, 512, 0, 0, nullptr, 0) != ESP_OK) { ESP_LOGE(kTag, "UART driver install failed"); return false; }
  if (uart_param_config(kPort, &cfg) != ESP_OK) { ESP_LOGE(kTag, "UART configuration failed"); return false; }
  if (uart_set_pin(kPort, g_pins.tx, g_pins.rx >= 0 ? g_pins.rx : UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE) != ESP_OK) {
    ESP_LOGE(kTag, "UART pins failed");
    return false;
  }
  if (g_pins.dtr >= 0) {
    gpio_config_t out{};
    out.pin_bit_mask = 1ULL << g_pins.dtr;
    out.mode = GPIO_MODE_OUTPUT;
    gpio_config(&out);
    set_dtr(false);
  }
  configure_input(g_pins.cts);
  configure_input(g_pins.dsr);
  configure_input(g_pins.ri);
  configure_input(g_pins.dcd);
  // a node that starts does not know what the control unit was left doing: the drivers are switched off before anything else is sent
  if (g_stop.safe_state_on_restart) eh3d::bungard::drivers_off(g_line, g_latch, false);
  nodeguard::expect_task("eh3d-uart-tx");
  // The writer outranks the network tasks: a late chunk is a pause in the middle of a move.
  if (xTaskCreate(writer_task, "eh3d-uart-tx", 3072, nullptr, configMAX_PRIORITIES - 3, &g_writer) != pdPASS) return false;
  if (g_stop.safe_state_on_restart && esp_register_shutdown_handler(safe_state_before_restart) != ESP_OK) ESP_LOGE(kTag, "the stop before a restart could not be registered");
  ESP_LOGI(kTag, "control unit line ready: %d baud, TX %d, RX %d, DTR %d, queue %u bytes", kBaud, g_pins.tx, g_pins.rx, g_pins.dtr, static_cast<unsigned>(queue_bytes));
  return true;
}

std::size_t queue_free() {
  if (g_lock == nullptr) return 0;
  xSemaphoreTake(g_lock, portMAX_DELAY);
  const std::size_t n = g_queue->free();
  xSemaphoreGive(g_lock);
  return n;
}

std::size_t queue_size() {
  if (g_lock == nullptr) return 0;
  xSemaphoreTake(g_lock, portMAX_DELAY);
  const std::size_t n = g_queue->size();
  xSemaphoreGive(g_lock);
  return n;
}

bool enqueue(const std::uint8_t* data, std::size_t n) {
  if (g_lock == nullptr) return false;   // the line was never started (machine.pinout.enabled off)
  xSemaphoreTake(g_lock, portMAX_DELAY);
  const bool ok = g_queue->push(data, n);
  if (ok) g_enq_total += static_cast<std::uint32_t>(n);
  xSemaphoreGive(g_lock);
  if (ok) wake_writer();
  return ok;
}

bool enqueue_spindle_event(std::uint32_t rpm, bool reverse) {
  if (g_lock == nullptr) return false;
  xSemaphoreTake(g_lock, portMAX_DELAY);
  const bool ok = g_event_count < kMaxEvents;
  if (ok) g_events[g_event_count++] = {g_enq_total, rpm, reverse};
  xSemaphoreGive(g_lock);
  if (ok) wake_writer();
  return ok;
}

void drop_spindle_events() {
  if (g_lock == nullptr) return;
  xSemaphoreTake(g_lock, portMAX_DELAY);
  g_event_count = 0;
  xSemaphoreGive(g_lock);
}

bool queue_busy() {
  if (g_lock == nullptr) return false;
  xSemaphoreTake(g_lock, portMAX_DELAY);
  const bool busy = g_queue->size() > 0 || g_event_count > 0;
  xSemaphoreGive(g_lock);
  return busy;
}

void flush_queue() {
  if (g_lock == nullptr) return;
  xSemaphoreTake(g_lock, portMAX_DELAY);
  g_queue->clear();
  g_event_count = 0;
  g_pop_total = g_enq_total;
  xSemaphoreGive(g_lock);
}

void send_drivers_off() {
  if (g_lock == nullptr) return;
  // a chunk the writer already took out of the queue is written before the 0xC0, never after it
  if (g_tx != nullptr) xSemaphoreTake(g_tx, portMAX_DELAY);
  flush_queue();
  // 0xC0, then the release of the latch where the control unit's own spindle was told to run (0xC0 does not reach it)
  eh3d::bungard::drivers_off(g_line, g_latch, g_stop.drop_tx_fifo);
  if (g_tx != nullptr) xSemaphoreGive(g_tx);
}

void release_unit_spindle() {
  if (g_lock == nullptr) return;
  if (g_tx != nullptr) xSemaphoreTake(g_tx, portMAX_DELAY);
  eh3d::bungard::release_spindle(g_line, g_latch);
  if (g_tx != nullptr) xSemaphoreGive(g_tx);
}

void set_dtr(bool on) {
  if (g_lock == nullptr || g_pins.dtr < 0) return;
  gpio_set_level(static_cast<gpio_num_t>(g_pins.dtr), level_for(on) ? 1 : 0);
}

std::uint8_t input_lines() {
  if (g_lock == nullptr) return 0;
  std::uint8_t v = 0;
  if (read_input(g_pins.cts)) v |= 1;
  if (read_input(g_pins.dsr)) v |= 2;
  if (read_input(g_pins.ri)) v |= 4;
  if (read_input(g_pins.dcd)) v |= 8;
  return v;
}

std::uint32_t bytes_sent() { return g_sent.load(); }

std::size_t read_rx(std::uint8_t* out, std::size_t max) {
  if (g_lock == nullptr) return 0;
  const int n = uart_read_bytes(kPort, out, max, 0);
  return n > 0 ? static_cast<std::size_t>(n) : 0;
}

}  // namespace eh3d
