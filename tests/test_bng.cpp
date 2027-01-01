// =============================================================================
// EH3D-NODE-BUNGARD - tests/test_bng.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-BUNGARD - host tests of the spindle drive on the RS-485 line (a simulated drive stands for the real one), of the settings that wire the emergency stop, the brake on wrong
// tokens, the RS-485 line and the spindle drive, and of the pins that are offered with a warning. Nothing here touches hardware: the evidence is a simulator.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include <cstdio>
#include <cstring>
#include <deque>
#include <string>
#include <vector>

#include "../core/board.hpp"
#include "../core/node_config.hpp"
#include "../core/node_wiring.hpp"
#include "../core/vfd_huanyang.hpp"

static int failures = 0;
static int checks = 0;
#define CHECK(condition)                                                              \
  do {                                                                                \
    ++checks;                                                                         \
    if (!(condition)) {                                                               \
      ++failures;                                                                     \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #condition);                \
    }                                                                                 \
  } while (0)

using namespace eh3d;
using namespace eh3d::bungard;

namespace {

// A drive on the other end of the line: it answers the frames it is given the way the descriptions of the drive family say (an echo of a control or frequency frame, the value of a read).
class SimulatedDrive final : public vfd::Port {
 public:
  bool answers = true;
  std::uint16_t output_centihz = 0;
  std::vector<std::vector<std::uint8_t>> seen;
  void write(const std::uint8_t* data, std::size_t n) override {
    seen.emplace_back(data, data + n);
    if (!answers || n < 4) return;
    std::vector<std::uint8_t> reply;
    if (data[1] == vfd::kFunctionRead) {
      reply = {data[0], data[1], 0x03, data[3], static_cast<std::uint8_t>(output_centihz >> 8), static_cast<std::uint8_t>(output_centihz & 0xFF)};
      const std::uint16_t crc = vfd::crc16(reply.data(), reply.size());
      reply.push_back(static_cast<std::uint8_t>(crc & 0xFF));
      reply.push_back(static_cast<std::uint8_t>(crc >> 8));
    } else {
      if (data[1] == vfd::kFunctionControl && data[3] == vfd::kStopCommand) output_centihz = 0;   // a drive told to stop comes down to nothing
      reply.assign(data, data + n);   // the echo, with its own CRC
    }
    pending.insert(pending.end(), reply.begin(), reply.end());
  }
  std::size_t read(std::uint8_t* out, std::size_t room) override {
    std::size_t n = 0;
    while (n < room && !pending.empty()) { out[n++] = pending.front(); pending.pop_front(); }
    return n;
  }
  std::deque<std::uint8_t> pending;
};

std::vector<std::uint8_t> bytes(const vfd::Frame& f) { return std::vector<std::uint8_t>(f.bytes, f.bytes + f.length); }

void run(vfd::Controller& c, std::uint32_t& now, std::uint32_t ms) {
  for (std::uint32_t i = 0; i < ms; i += 5) { now += 5; c.tick(now); }
}

// A drive that is slow to answer and loses what reaches it while it works on a frame. The reply to the run order arrives after the stop was already sent.
class SlowDrive final : public vfd::Port {
 public:
  std::uint32_t now = 0;
  std::uint32_t takes_ms = 40;
  bool running = false;
  void write(const std::uint8_t* data, std::size_t n) override {
    if (n < 4 || busy_) return;   // lost: the drive is answering something else
    busy_ = true;
    at_ = now + takes_ms;
    reply_.assign(data, data + n);
    if (data[1] == vfd::kFunctionControl) running = data[3] != vfd::kStopCommand;
    if (data[1] == vfd::kFunctionRead) {
      const std::uint16_t hz = running ? 40000 : 0;
      reply_ = {data[0], data[1], 0x03, data[3], static_cast<std::uint8_t>(hz >> 8), static_cast<std::uint8_t>(hz & 0xFF)};
      const std::uint16_t crc = vfd::crc16(reply_.data(), reply_.size());
      reply_.push_back(static_cast<std::uint8_t>(crc & 0xFF));
      reply_.push_back(static_cast<std::uint8_t>(crc >> 8));
    }
  }
  std::size_t read(std::uint8_t* out, std::size_t room) override {
    if (!busy_ || now < at_) return 0;
    std::size_t n = 0;
    while (n < room && n < reply_.size()) { out[n] = reply_[n]; ++n; }
    reply_.erase(reply_.begin(), reply_.begin() + static_cast<std::ptrdiff_t>(n));
    if (reply_.empty()) busy_ = false;
    return n;
  }

 private:
  bool busy_ = false;
  std::uint32_t at_ = 0;
  std::vector<std::uint8_t> reply_;
};

void run_slow(vfd::Controller& c, SlowDrive& d, std::uint32_t ms) {
  for (std::uint32_t i = 0; i < ms; i += 5) { d.now += 5; c.tick(d.now); }
}

}  // namespace

// The stop of the drive is believed only once it says that it turns at nothing: an answer of an earlier order that arrives late is not the answer of the stop.
static void test_controller_stop_is_confirmed_by_the_frequency() {
  SlowDrive drive;
  vfd::VfdSettings s;
  vfd::Controller c(s, drive);
  run_slow(c, drive, 1000);
  c.command(24000, false);
  run_slow(c, drive, 65);   // the frequency is answered, the run order is on its way and its answer has not come
  CHECK(drive.running);
  c.command(0, false);      // the stop is sent into a drive that is busy, and is lost
  run_slow(c, drive, 5000);
  CHECK(!drive.running);
  CHECK(c.stopped() && !c.fault());

  // a drive that never comes down to nothing is a fault, never stopped
  SimulatedDrive stuck;
  vfd::VfdSettings quick;
  quick.stop_confirm_ms = 500;
  vfd::Controller k(quick, stuck);
  std::uint32_t now = 0;
  run(k, now, 100);
  k.command(24000, false);
  run(k, now, 100);
  k.command(0, false);
  for (int i = 0; i < 400; ++i) { stuck.output_centihz = 500; now += 5; k.tick(now); }
  CHECK(!k.stopped() && k.fault());
  stuck.output_centihz = 0;
  run(k, now, 300);
  CHECK(k.stopped() && !k.fault());
}

// After a stop that nobody confirmed, a new run in the same direction sends the run order again; a run that nobody answered is given up and never starts by itself.
static void test_controller_run_after_a_lost_stop_and_without_answer() {
  SimulatedDrive drive;
  vfd::VfdSettings s;
  s.reply_timeout_ms = 50;
  vfd::Controller c(s, drive);
  std::uint32_t now = 0;
  run(c, now, 100);
  c.command(12000, false);
  run(c, now, 100);
  drive.answers = false;
  c.command(0, false);
  run(c, now, 300);
  CHECK(c.fault() && !c.stopped());
  drive.answers = true;
  drive.seen.clear();
  c.command(12000, false);
  run(c, now, 100);
  bool run_sent = false;
  for (const auto& f : drive.seen) run_sent = run_sent || f == bytes(vfd::run_frame(1, false));
  CHECK(run_sent);

  c.command(0, false);
  run(c, now, 300);
  drive.answers = false;
  c.command(12000, false);
  run(c, now, 1000);
  drive.answers = true;
  drive.seen.clear();
  run(c, now, 1000);
  for (const auto& f : drive.seen) CHECK(f != bytes(vfd::run_frame(1, false)) && f != bytes(vfd::frequency_frame(1, 20000)));
  CHECK(c.fault());
  c.command(12000, false);   // a new order of the program clears it
  run(c, now, 100);
  CHECK(!c.fault());
}

static void test_crc_and_frames() {
  // the classic Modbus RTU request 01 03 00 00 00 01 has CRC 84 0A (low byte first)
  const std::uint8_t request[] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x01};
  CHECK(vfd::crc16(request, sizeof request) == 0x0A84);
  const vfd::Frame run_fwd = vfd::run_frame(1, false);
  CHECK(run_fwd.length == 6 && run_fwd.bytes[0] == 1 && run_fwd.bytes[1] == 0x03 && run_fwd.bytes[2] == 0x01 && run_fwd.bytes[3] == 0x01);
  CHECK(vfd::run_frame(1, true).bytes[3] == 0x11 && vfd::stop_frame(1).bytes[3] == 0x08);
  const vfd::Frame freq = vfd::frequency_frame(2, 40000);   // 400.00 Hz
  CHECK(freq.length == 7 && freq.bytes[0] == 2 && freq.bytes[1] == 0x05 && freq.bytes[2] == 0x02 && freq.bytes[3] == 0x9C && freq.bytes[4] == 0x40);
  // every frame ends with the CRC of what comes before it
  for (const vfd::Frame& f : {run_fwd, vfd::stop_frame(1), freq, vfd::read_frame(1, vfd::kReadOutputFrequency)}) {
    const std::uint16_t crc = vfd::crc16(f.bytes, f.length - 2);
    CHECK(f.bytes[f.length - 2] == (crc & 0xFF) && f.bytes[f.length - 1] == (crc >> 8));
  }
  // the speed is the same share of the top frequency as of the top speed
  CHECK(vfd::centihz_for(24000, 24000, 400) == 40000 && vfd::centihz_for(12000, 24000, 400) == 20000 && vfd::centihz_for(0, 24000, 400) == 0);
  CHECK(vfd::centihz_for(30000, 24000, 400) == 40000);   // never above the top
  CHECK(vfd::centihz_for(100, 0, 400) == 0);
  // a reply counts only with the right address, function and CRC
  const vfd::Frame sent = vfd::run_frame(1, false);
  CHECK(vfd::reply_matches(sent, sent.bytes, sent.length));
  std::uint8_t bad_crc[8];
  std::memcpy(bad_crc, sent.bytes, sent.length);
  bad_crc[sent.length - 1] ^= 0x01;
  CHECK(!vfd::reply_matches(sent, bad_crc, sent.length));
  const vfd::Frame other = vfd::run_frame(2, false);
  CHECK(!vfd::reply_matches(sent, other.bytes, other.length));
  CHECK(!vfd::reply_matches(sent, sent.bytes, 2));
}

static void test_controller_starts_in_order() {
  SimulatedDrive drive;
  vfd::VfdSettings s;
  vfd::Controller c(s, drive);
  std::uint32_t now = 0;
  run(c, now, 100);   // the first thing a node says to the drive is a stop: it does not assume the spindle is at rest
  CHECK(!drive.seen.empty() && drive.seen[0] == bytes(vfd::stop_frame(1)) && c.stopped() && !c.fault());
  drive.seen.clear();
  c.command(12000, false);
  run(c, now, 200);
  // the frequency first, then the run command: never a start at a speed that was not asked for
  CHECK(drive.seen.size() >= 2 && drive.seen[0] == bytes(vfd::frequency_frame(1, 20000)) && drive.seen[1] == bytes(vfd::run_frame(1, false)));
  CHECK(!c.stopped() && !c.fault());
  // a new speed sends the frequency again and not the run command
  drive.seen.clear();
  c.command(6000, false);
  run(c, now, 100);
  CHECK(drive.seen.size() >= 1 && drive.seen[0] == bytes(vfd::frequency_frame(1, 10000)));
  for (const auto& f : drive.seen) CHECK(f != bytes(vfd::run_frame(1, false)));
  // the other direction sends the run command for it
  drive.seen.clear();
  c.command(6000, true);
  run(c, now, 100);
  bool reverse_sent = false;
  for (const auto& f : drive.seen) reverse_sent = reverse_sent || f == bytes(vfd::run_frame(1, true));
  CHECK(reverse_sent);
}

static void test_controller_stop_wins_and_reports_silence() {
  SimulatedDrive drive;
  vfd::VfdSettings s;
  s.reply_timeout_ms = 50;
  s.tries = 3;
  vfd::Controller c(s, drive);
  std::uint32_t now = 0;
  run(c, now, 100);
  c.command(24000, false);
  run(c, now, 100);
  CHECK(!c.stopped());
  // a stop given while the drive is silent is sent at once and repeated, then reported: the drive is never taken for stopped
  drive.answers = false;
  drive.seen.clear();
  c.command(0, false);
  run(c, now, 400);
  std::size_t stops = 0;
  for (const auto& f : drive.seen) if (f == bytes(vfd::stop_frame(1))) ++stops;
  CHECK(stops >= 3);               // the tries of the settings, and the stop goes on being sent until the drive answers it
  CHECK(c.fault() && !c.stopped());
  // the drive comes back: the next order is sent and the fault goes
  drive.answers = true;
  c.command(0, false);
  run(c, now, 100);
  CHECK(c.stopped() && !c.fault());
  // a stop preempts a frame of an earlier order that is still waiting for its answer
  drive.answers = false;
  c.command(12000, false);
  run(c, now, 10);
  drive.answers = true;
  drive.seen.clear();
  c.command(0, false);
  run(c, now, 20);
  CHECK(!drive.seen.empty() && drive.seen[0] == bytes(vfd::stop_frame(1)));
}

static void test_controller_polls_the_output_frequency() {
  SimulatedDrive drive;
  vfd::VfdSettings s;
  s.poll_ms = 100;
  vfd::Controller c(s, drive);
  std::uint32_t now = 0;
  run(c, now, 50);
  CHECK(c.output_centihz() == 0);
  c.command(24000, false);
  drive.output_centihz = 12345;
  run(c, now, 500);
  CHECK(c.output_centihz() == 12345);
  // a drive that is stopped is not polled
  c.command(0, false);
  run(c, now, 100);
  drive.seen.clear();
  run(c, now, 500);
  CHECK(drive.seen.empty());
  // noise nobody asked for is thrown away, and garbage that fills the buffer does not wedge the controller
  drive.pending.assign(40, 0xAA);
  run(c, now, 50);
  CHECK(drive.pending.empty());
}

static void test_settings_wiring() {
  const config::Settings s = config::default_settings("a1b2c3");
  // the new sections are there with conservative values: the stop input and the drive on the line are off
  CHECK(!s.machine.estop.enabled && !s.machine.estop.active_low && s.machine.estop.release_ms == 50);
  CHECK(s.machine.spindle.drive == config::SpindleDrive::kAnalog && s.machine.spindle.boot_settle_ms == 3000);
  CHECK(s.machine.link.brake_free_tries == 5 && s.machine.link.brake_first_wait_ms == 1000 && s.machine.link.brake_max_wait_ms == 300000);
  CHECK(s.machine.rs485.baud == 9600 && s.machine.vfd.slave == 1 && s.machine.vfd.max_hz == 400);
  CHECK(config::validate(s).empty() || !board::kHasEthernet);
  CHECK(config::machine_warnings(s.machine).empty());   // the factory pins warn about nothing

  // they go out and come back through the settings document
  config::Settings t = s;
  t.machine.estop.enabled = true;
#if defined(EH3D_BOARD_P4_ETH)
  const int pin_stop = 48, pin_tx = 14, pin_rx = 15, pin_de = 16;
#else
  const int pin_stop = 39, pin_tx = 40, pin_rx = 41, pin_de = 42;   // free pins of both ESP32-S3 profiles
#endif
  t.machine.estop.pin = pin_stop;
  t.machine.spindle.drive = config::SpindleDrive::kModbus;
  t.machine.rs485.tx = pin_tx; t.machine.rs485.rx = pin_rx; t.machine.rs485.de = pin_de;
  t.machine.link.brake_free_tries = 3;
  config::Settings back;
  config::Problems problems;
  if (board::kHasEthernet) {   // the board with no cable asks for a Wi-Fi network first, so its document is not valid as it stands
    CHECK(config::load(config::to_json(t, true), config::default_settings("a1b2c3"), back, problems));
    CHECK(back.machine.estop.enabled && back.machine.estop.pin == pin_stop && back.machine.spindle.drive == config::SpindleDrive::kModbus);
    CHECK(back.machine.rs485.tx == pin_tx && back.machine.rs485.de == pin_de && back.machine.link.brake_free_tries == 3);
  }

  // the pieces are built from the settings
  const TokenBrake brake = brake_from(t.machine.link);
  TokenBrake copy = brake;
  copy.failed(0); copy.failed(1);
  CHECK(!copy.locked(2));
  copy.failed(2);
  CHECK(copy.locked(3));   // the third wrong token locks
  config::LinkSetting no_brake;
  no_brake.brake_free_tries = 0;
  TokenBrake off = brake_from(no_brake);
  for (int i = 0; i < 20; ++i) off.failed(static_cast<std::uint32_t>(i));
  CHECK(!off.locked(21));
  CHECK(!estop_from(s.machine.estop).enabled && estop_from(t.machine.estop).enabled);
  config::EstopSetting no_pin = t.machine.estop;
  no_pin.pin = -1;
  CHECK(!estop_from(no_pin).enabled);   // a stop with no pin to read is not read
  const vfd::VfdSettings v = vfd_from(t.machine);
  CHECK(v.slave == 1 && v.max_rpm == 24000 && v.max_hz == 400 && v.tries == 3);
}

static void test_settings_checks() {
  using config::Problem;
  const auto has = [](const config::Problems& p, const char* path, const char* code) {
    for (const Problem& x : p) if (x.path == path && x.code == code) return true;
    return false;
  };
  config::MachineSettings m = config::default_settings("a1b2c3").machine;
  config::Problems p;
  // the stop input needs a pin once it is on, and the pin may not be taken by something else
  m.estop.enabled = true;
  m.estop.pin = -1;
  config::machine_validate(m, p);
  CHECK(has(p, "machine.estop.pin", "required"));
  m.estop.pin = m.lamps.home_x;
  if (m.estop.pin >= 0) {
    p.clear();
    config::machine_validate(m, p);
    CHECK(has(p, "machine.estop.pin", "conflict"));
  }
  // the drive on the line needs its three pins, and they may not be shared
  m = config::default_settings("a1b2c3").machine;
  m.spindle.drive = config::SpindleDrive::kModbus;
  m.rs485.tx = -1; m.rs485.rx = -1; m.rs485.de = -1;
  p.clear();
  config::machine_validate(m, p);
  CHECK(has(p, "machine.rs485.tx", "required") && has(p, "machine.rs485.rx", "required") && has(p, "machine.rs485.de", "required"));
  // with the drive on the line the analog pins are not claimed: a conflict there is no problem
  m = config::default_settings("a1b2c3").machine;
  m.spindle.drive = config::SpindleDrive::kModbus;
  m.rs485.tx = board::kFactorySpindlePwm; m.rs485.rx = board::kFactorySpindleFwd; m.rs485.de = board::kFactorySpindleRev;
  p.clear();
  config::machine_validate(m, p);
  CHECK(!has(p, "machine.rs485.tx", "conflict") && !has(p, "machine.rs485.rx", "conflict") && !has(p, "machine.rs485.de", "conflict"));
  // a brake whose longest wait is shorter than its first is refused
  m = config::default_settings("a1b2c3").machine;
  m.link.brake_first_wait_ms = 5000;
  m.link.brake_max_wait_ms = 1000;
  p.clear();
  config::machine_validate(m, p);
  CHECK(has(p, "machine.link.brake_first_wait_ms", "range"));
  // the drive kind is read from text and a wrong one is refused
  config::Settings out;
  config::Problems q;
  config::read_settings(json::Value(), out, q);   // a value that is not an object
  CHECK(!q.empty());
  json::Value document;
  CHECK(json::parse("{\"machine\":{\"spindle\":{\"drive\":\"modbus\"}}}", document));
  q.clear();
  config::read_settings(document, out, q);
  CHECK(q.empty() && out.machine.spindle.drive == config::SpindleDrive::kModbus);
  CHECK(json::parse("{\"machine\":{\"spindle\":{\"drive\":\"pwm2\"}}}", document));
  q.clear();
  config::read_settings(document, out, q);
  CHECK(has(q, "machine.spindle.drive", "invalid"));
}

static void test_pin_warnings() {
#if defined(EH3D_BOARD_P4_ETH)
  // the native USB pair is offered, with a warning, instead of being refused
  for (const int gpio : {24, 25}) {
    CHECK(board::assignable(gpio) && std::string(board::pin_warning(gpio)) == "usb_console" && board::pin_info(gpio).use == board::PinUse::kCaution);
  }
  CHECK(std::string(board::pin_warning(2)).empty() && std::string(board::pin_warning(26)).empty() && std::string(board::pin_warning(6)).empty());
  config::MachineSettings m = config::default_settings("a1b2c3").machine;
  m.uart.cts = 24;
  config::Problems p;
  config::machine_validate(m, p);
  bool refused = false;
  for (const config::Problem& x : p) refused = refused || x.path == "machine.uart.cts";
  CHECK(!refused);   // offered: no problem
  const config::Problems w = config::machine_warnings(m);
  bool warned = false;
  for (const config::Problem& x : w) warned = warned || (x.path == "machine.uart.cts" && x.code == "usb_console");
  CHECK(warned);
  // the factory pins give no warning (HOME X, Y, Z and ENABLE sit on the JTAG pins GPIO 2..5, which cost nothing unless a probe is used)
  CHECK(config::machine_warnings(config::default_settings("a1b2c3").machine).empty());
  // no Wi-Fi on this chip
  config::Settings s = config::default_settings("a1b2c3");
  s.uplink = config::Uplink::kWifi;
  bool no_wifi = false;
  for (const config::Problem& x : config::validate(s)) no_wifi = no_wifi || (x.path == "uplink" && x.code == "not_available");
  CHECK(no_wifi);
  s = config::default_settings("a1b2c3");
  s.ap.enabled = true;
  no_wifi = false;
  for (const config::Problem& x : config::validate(s)) no_wifi = no_wifi || (x.path == "ap.enabled" && x.code == "not_available");
  CHECK(no_wifi);
  // the Ethernet of the module: the pins are the ones the table keeps for the PHY
  for (const int gpio : {board::kEthMdc, board::kEthMdio, board::kEthPhyReset, board::kEthRefClockIn, board::kEthTxEn, board::kEthTxd0, board::kEthTxd1, board::kEthCrsDv, board::kEthRxd0, board::kEthRxd1})
    CHECK(board::pin_info(gpio).reason == board::Reserved::kEthernet && !board::assignable(gpio));
  CHECK(std::string(board::kEthPhy) == "ip101gri" && !board::kHasWifi);
  // the proposals for the stop and the RS-485 line are offered and distinct from the factory pins
  const int proposed[] = {board::kProposedEstop, board::kProposedRs485Tx, board::kProposedRs485Rx, board::kProposedRs485De};
  for (const int gpio : proposed) CHECK(board::assignable(gpio) && std::string(board::pin_warning(gpio)).empty());
  for (std::size_t i = 0; i < 4; ++i)
    for (std::size_t j = i + 1; j < 4; ++j) CHECK(proposed[i] != proposed[j]);
  for (const int gpio : proposed)
    for (const int f : {board::kFactoryUartTx, board::kFactoryUartRx, board::kFactoryUartDtr, board::kFactoryUartDcd, board::kFactoryUartRi, board::kFactoryHomeX, board::kFactoryHomeY,
                        board::kFactoryHomeZ, board::kFactoryEnable, board::kFactoryTool, board::kFactorySpindlePwm, board::kFactorySpindleFwd, board::kFactorySpindleRev})
      CHECK(gpio != f);
#else
  // the ESP32-S3 boards offer nothing with a warning, have a radio, and propose no pin for the stop nor the line
  CHECK(board::kHasWifi);
  for (int gpio = board::kFirstGpio; gpio <= board::kLastGpio; ++gpio) CHECK(std::string(board::pin_warning(gpio)).empty());
  CHECK(board::kProposedEstop == -1 && board::kProposedRs485Tx == -1);
  CHECK(config::machine_warnings(config::default_settings("a1b2c3").machine).empty());
#endif
}

static void test_stop_edge() {
  StopEdge e;
  CHECK(!e.update(false, false) && !e.active());
  CHECK(e.update(true, false) && e.active());          // the press begins a stop once
  CHECK(!e.update(true, false));                        // and holding it does not begin it again
  CHECK(!e.update(false, true) && e.active());          // an image being written takes over: still the same stop
  CHECK(!e.update(false, false) && !e.active());
  CHECK(e.update(false, true));                         // an image begins a stop of its own
  CHECK(!e.update(false, true));
  CHECK(!e.update(false, false) && e.update(true, true));
}

// the pins of the machine can be switched off, and are off from the start where the pin table is a proposal; the bytes of the frames of the drive are settings
static void test_pinout_and_frame_codes() {
  const config::Settings s = config::default_settings("a1b2c3");
#if defined(EH3D_BOARD_P4_ETH)
  CHECK(!s.machine.pinout.enabled);
#else
  CHECK(s.machine.pinout.enabled);
#endif
  CHECK(!s.machine.vfd.frames_confirmed);
  CHECK(bytes(vfd::stop_frame(1, bungard::vfd_from(s.machine).codes)) == bytes(vfd::stop_frame(1)));
  CHECK(bytes(vfd::run_frame(1, true, bungard::vfd_from(s.machine).codes)) == bytes(vfd::run_frame(1, true)));

  config::Settings out;
  config::Problems problems;
  CHECK(config::load("{\"machine\":{\"pinout\":{\"enabled\":true},\"vfd\":{\"fn_control\":6,\"stop\":9,\"run_forward\":2,\"frames_confirmed\":true}}}", s, out, problems) || !board::kHasEthernet);
  CHECK(out.machine.pinout.enabled && out.machine.vfd.frames_confirmed);
  const vfd::FrameCodes codes = bungard::vfd_from(out.machine).codes;
  CHECK(codes.control == 6 && codes.stop == 9 && codes.run_forward == 2 && codes.run_reverse == 17);
  const vfd::Frame stop = vfd::stop_frame(1, codes);
  CHECK(stop.bytes[1] == 6 && stop.bytes[3] == 9);
  const std::string stored = config::to_json(out, true);
  CHECK(stored.find("\"pinout\":{\"enabled\":true}") != std::string::npos && stored.find("\"fn_control\":6") != std::string::npos);

  // a controller given other codes sends them
  SimulatedDrive drive;
  vfd::VfdSettings v;
  v.codes = codes;
  vfd::Controller c(v, drive);
  std::uint32_t now = 0;
  run(c, now, 100);
  CHECK(!drive.seen.empty() && drive.seen[0] == bytes(vfd::stop_frame(1, codes)) && c.stopped());

  // a stop that reads as a run order is refused while the drive on the line is used
  config::MachineSettings m = s.machine;
  m.spindle.drive = config::SpindleDrive::kModbus;
  m.rs485.tx = m.rs485.rx = m.rs485.de = -1;
  m.vfd.stop = m.vfd.run_forward;
  config::Problems bad;
  config::machine_validate(m, bad);
  bool conflict = false;
  for (const config::Problem& p : bad) conflict = conflict || (p.path == "machine.vfd.stop" && p.code == "conflict");
  CHECK(conflict);

  // one code for both directions is refused too
  m.vfd.stop = s.machine.vfd.stop;
  m.vfd.run_reverse = m.vfd.run_forward;
  config::Problems same;
  config::machine_validate(m, same);
  bool both = false;
  for (const config::Problem& p : same) both = both || (p.path == "machine.vfd.run_reverse" && p.code == "conflict");
  CHECK(both);
}

int main() {
  test_pinout_and_frame_codes();
  test_crc_and_frames();
  test_controller_starts_in_order();
  test_controller_stop_wins_and_reports_silence();
  test_controller_polls_the_output_frequency();
  test_controller_stop_is_confirmed_by_the_frequency();
  test_controller_run_after_a_lost_stop_and_without_answer();
  test_settings_wiring();
  test_settings_checks();
  test_pin_warnings();
  test_stop_edge();
  std::printf("%d checks, %d failures\n", checks, failures);
  return failures == 0 ? 0 : 1;
}
