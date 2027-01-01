// =============================================================================
// EH3D-NODE-BUNGARD - core/node_config.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-BUNGARD - the settings of a Bungard node: what the web panel edits, what is stored in flash and what the firmware obeys.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
//
// One document (JSON) holds everything that differs from node to node, so the same firmware image serves every node and nothing secret has to be compiled in. This file only reads,
// checks and writes that document; it touches no hardware, so all of it is tested on a computer. Passwords and the access token of the control link are never written back to the panel:
// a section sent without one (or with an empty one) keeps the stored one, "<name>_clear": true erases it, and "password_set" / "token_set" tell the panel that there is one.
//
// The `machine` section is what used to be fixed when the image was built: the control link (port, access token, idle time, queue), the serial line to the control unit and its
// handshake lines, the lamp inputs and the spindle outputs. The factory values below are the values the first prototype was built with.
#pragma once
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "board.hpp"
#include "config_common.hpp"
#include "json.hpp"
#include "node_settings.hpp"
#include "server_update.hpp"
#include "stored_load.hpp"

namespace eh3d::config {

// How the spindle is driven (see SpindleSetting::drive).
enum class SpindleDrive { kAnalog, kModbus };
inline const char* to_text(SpindleDrive d) { return d == SpindleDrive::kModbus ? "modbus" : "analog"; }

// The control link: the TCP port the program on the network connects to, who may drive the machine and how long an armed session may stay silent.
struct LinkSetting {
  int port = 5800;
  std::string token;          // write-only: empty means the node refuses to be controlled (unless allow_open)
  bool allow_open = false;    // accept control with no token (a bench setting)
  bool allow_plain_token = false;   // also accept the token in the clear (Hello), for a program that cannot give the proof of it yet (HelloMac)
  int idle_ms = 3000;         // an armed session that sends nothing for this long is stopped
  int hello_timeout_ms = 5000;   // a connection with no good Hello after this long is closed (1000 to 60000; 0 in a file is read as 5000)
  int max_bad_hellos = 5;     // a connection that sends this many wrong Hellos is closed (0: no limit)
  int queue_bytes = 262144;   // what the node can hold for the control unit (kept in the external RAM: a job of a minute or two)
  bool finish_on_loss = false;   // when the program goes away, finish the job already in the queue instead of stopping at once
  int max_drain_s = 600;      // the most seconds it may go on alone
  // The brake on wrong tokens across connections (core/token_brake.hpp): after this many wrong tokens in a row (0: no brake) every Hello is refused for a wait that starts at the
  // first value and doubles up to the longest.
  int brake_free_tries = 5;
  int brake_first_wait_ms = 1000;
  int brake_max_wait_ms = 300000;
};

// The serial line to the control unit (38400 8N1) and its handshake lines. -1: not wired (only the transmit pin is required).
struct UartSetting {
  int tx = board::kFactoryUartTx;
  int rx = board::kFactoryUartRx;
  int dtr = board::kFactoryUartDtr;
  int dcd = board::kFactoryUartDcd;
  int ri = board::kFactoryUartRi;
  int cts = -1;
  int dsr = -1;
  bool rs232_inverted = true;   // the RS-232 transceiver inverts the control lines (a MAX3232 does)
};

// The five lamps of the control unit, read through a buffer transistor.
struct LampsSetting {
  int home_x = board::kFactoryHomeX;
  int home_y = board::kFactoryHomeY;
  int home_z = board::kFactoryHomeZ;
  int enable = board::kFactoryEnable;
  int tool = board::kFactoryTool;
  bool active_low = true;   // a lit lamp pulls the pin low
};

// The spindle outputs: a speed PWM for a 0-10 V converter and the run / direction lines.
struct SpindleSetting {
  int max_rpm = 24000;          // the speed at full signal; 0: no spindle output
  int pwm_pin = board::kFactorySpindlePwm;
  int pwm_hz = 2000;
  bool pwm_inverted = false;
  int fwd_pin = board::kFactorySpindleFwd;              // -1: not wired
  int rev_pin = board::kFactorySpindleRev;              // -1: not wired
  bool dir_single = false;      // one run line (fwd) and one direction line (rev) instead of two run lines
  bool outputs_active_low = false;
  int reverse_delay_ms = 3000;  // how long the spindle must have been stopped before it may turn the other way
  // How the speed and the direction reach the spindle: "analog" (the PWM for a 0-10 V converter and the run lines above: the control unit of the rack or any drive with analog inputs) or
  // "modbus" (a drive on the RS-485 line, below: the Huanyang HY02D223B). With "modbus" the three pins above are not used.
  SpindleDrive drive = SpindleDrive::kAnalog;
  // After a restart the spindle may still be coasting in a direction nobody remembers: no start is taken for this long (0: no wait).
  int boot_settle_ms = 3000;
};

// The RS-485 line of the spindle drive: UART 2 of the chip with the driver-enable of the transceiver on the RTS pin. 8 data bits, no parity, 1 stop bit.
struct Rs485Setting {
  int tx = board::kProposedRs485Tx;
  int rx = board::kProposedRs485Rx;
  int de = board::kProposedRs485De;
  int baud = 9600;
};

// The spindle drive on that line (used when spindle.drive is "modbus"); the speed at max_hz is spindle.max_rpm.
struct VfdSetting {
  int slave = 1;
  int max_hz = 400;            // the GDZ 80-2.2 spindle turns 24000 rpm at 400 Hz
  int reply_timeout_ms = 300;
  int tries = 3;               // sends of a frame before the drive is reported as not answering
  int poll_ms = 1000;          // how often the output frequency is read while it runs (0: never)
  // The bytes of the frames. The values are those of the public descriptions of the drive family and are NOT CONFIRMED against the manual of the drive: they are settings so that
  // a drive that answers otherwise needs no new firmware. frames_confirmed is set by the person once the frames have been tried on the bench; until then the node says so.
  bool frames_confirmed = false;
  int fn_control = 3;
  int fn_read = 4;
  int fn_frequency = 5;
  int run_forward = 1;
  int run_reverse = 17;
  int stop = 8;
  int read_frequency = 1;
};

// The physical emergency stop (core/estop_input.hpp): OFF until a pin and the wiring say otherwise. A pressed stop cuts the spindle and the movement in the firmware; the cut that
// does not depend on the firmware is the button's second contact on the carrier board (docs/WIRING.md).
struct EstopSetting {
  bool enabled = false;
  int pin = board::kProposedEstop;
  bool active_low = false;     // false (the safe way): the pin is high when the stop is pressed, the loop of the button is a normally closed contact to ground that a press or a broken wire opens (the pull-up of the pin then reads high); true: a normally open contact to ground
  int release_ms = 50;         // the released level must last this long before the stop counts as released
};

// The self-check (core/self_check.hpp): the node judges its own status and says it with codes. The limits are here, never in the code.
struct SelfCheckSetting {
  bool enabled = true;
  int queue_percent = 90;     // the queue for the control unit this full is reported (50..100)
  int idle_ms_max = 10000;    // an idle time of the link longer than this is reported (200..60000)
  int grace_s = 30;           // after the start the network and the link get this long before their absence is reported (0..600)
};

// The firmware uploaded from the panel: it is set to boot only with the signature of the key of the releases (core/upload_sig.hpp).
// The firmware sent by EH3D-SERVER (core/server_update.hpp): off from the factory, and it takes the key the server made for this node.
struct UpdateSetting {
  bool allow_unsigned_upload = false;   // a bench setting: an uploaded image without a signature is also installed (a signature that is sent is always checked)
  bool server_enabled = false;          // the node takes an update sent by the server; off: every request of it is refused
  std::string server_key;               // 64 lowercase hex characters, write-only like a password; empty: every request is refused
};

// The master switch of the pins of the machine (the serial line to the control unit, the lamps, the spindle and the drive on the RS-485 line). Off: the node touches none of them and
// takes no order to move; the network, the panel and the emergency-stop input go on working. It is OFF until the person turns it on where the pin table of the board is a proposal
// that nobody has checked (the ESP32-P4 on the carrier board: board::kPinoutOnByDefault), and on for the ESP32-S3 boards.
struct PinoutSetting {
  bool enabled = board::kPinoutOnByDefault;
};

// What a stop and a restart put on the line to the control unit, beyond the drivers-off byte. Both off: neither has been run on a board. A firmware built with the option of the
// same name (Kconfig) does it whatever the setting says (effective_stop()). Read when the node starts.
struct StopSetting {
  bool drop_tx_fifo = false;            // a stop empties the transmit FIFO of the chip before the drivers-off byte
  bool safe_state_on_restart = false;   // drivers off when the node starts and before it restarts
};

// What the node does: a setting adds to what the build turned on and never takes it away.
inline StopSetting effective_stop(const StopSetting& set, const StopSetting& built) {
  return {set.drop_tx_fifo || built.drop_tx_fifo, set.safe_state_on_restart || built.safe_state_on_restart};
}

struct MachineSettings {
  PinoutSetting pinout;
  StopSetting stop;
  LinkSetting link;
  UartSetting uart;
  LampsSetting lamps;
  SpindleSetting spindle;
  Rs485Setting rs485;
  VfdSetting vfd;
  EstopSetting estop;
  SelfCheckSetting selfcheck;
  UpdateSetting update;
};

struct Settings : NodeSettings {   // what every node has (core/node_settings.hpp) and the machine's own
  MachineSettings machine;
};

// ---- the defaults of a node that has never been configured ---------------------------------------------------------------------

// `mac_tail` is the last three bytes of the node's MAC as six lowercase hexadecimal digits: it makes the first identity unique.
inline Settings default_settings(std::string_view mac_tail) {
  Settings s;
  node_defaults(s, mac_tail);
  return s;
}

// ---- reading -------------------------------------------------------------------------------------------------------------------

// Applies the members of a `machine` object on top of `m`; whatever the object omits stays as it was. `prefix` is the path the problems are reported under ("machine." in the whole document, "" for the
// object on its own).
inline void machine_read(const json::Value& machine, MachineSettings& m, Problems& problems, const std::string& prefix = "machine.") {
  using namespace detail;
  if (!machine.is_object()) { bad(problems, prefix.empty() ? "" : prefix.substr(0, prefix.size() - 1), "invalid"); return; }
  const int last = board::kLastGpio;
  if (const json::Value* pinout = machine.get("pinout"); pinout != nullptr && pinout->is_object()) {
    read_bool(*pinout, "enabled", m.pinout.enabled, prefix + "pinout.enabled", problems);
  } else if (machine.get("pinout") != nullptr) bad(problems, prefix + "pinout", "invalid");
  if (const json::Value* stop = machine.get("stop"); stop != nullptr && stop->is_object()) {
    read_bool(*stop, "drop_tx_fifo", m.stop.drop_tx_fifo, prefix + "stop.drop_tx_fifo", problems);
    read_bool(*stop, "safe_state_on_restart", m.stop.safe_state_on_restart, prefix + "stop.safe_state_on_restart", problems);
  } else if (machine.get("stop") != nullptr) bad(problems, prefix + "stop", "invalid");
  if (const json::Value* link = machine.get("link"); link != nullptr && link->is_object()) {
    const std::string p = prefix + "link.";
    read_int(*link, "port", m.link.port, 1, 65535, p + "port", problems);
    read_secret(*link, "token", m.link.token, p + "token", problems);
    read_bool(*link, "allow_open", m.link.allow_open, p + "allow_open", problems);
    read_bool(*link, "allow_plain_token", m.link.allow_plain_token, p + "allow_plain_token", problems);
    read_int(*link, "idle_ms", m.link.idle_ms, 1, 3600000, p + "idle_ms", problems);
    read_int(*link, "hello_timeout_ms", m.link.hello_timeout_ms, 0, 3600000, p + "hello_timeout_ms", problems);
    if (m.link.hello_timeout_ms == 0) m.link.hello_timeout_ms = 5000;   // there is no "no limit": a settings file of an older version that says 0 gets the default, so a silent client cannot hold the only link
    read_int(*link, "max_bad_hellos", m.link.max_bad_hellos, 0, 1000, p + "max_bad_hellos", problems);
    read_int(*link, "queue_bytes", m.link.queue_bytes, 1, 4 * 1024 * 1024, p + "queue_bytes", problems);
    read_bool(*link, "finish_on_loss", m.link.finish_on_loss, p + "finish_on_loss", problems);
    read_int(*link, "max_drain_s", m.link.max_drain_s, 1, 86400, p + "max_drain_s", problems);
    read_int(*link, "brake_free_tries", m.link.brake_free_tries, 0, 100, p + "brake_free_tries", problems);
    read_int(*link, "brake_first_wait_ms", m.link.brake_first_wait_ms, 0, 3600000, p + "brake_first_wait_ms", problems);
    read_int(*link, "brake_max_wait_ms", m.link.brake_max_wait_ms, 0, 3600000, p + "brake_max_wait_ms", problems);
  } else if (machine.get("link") != nullptr) bad(problems, prefix + "link", "invalid");
  if (const json::Value* uart = machine.get("uart"); uart != nullptr && uart->is_object()) {
    const std::string p = prefix + "uart.";
    read_int(*uart, "tx", m.uart.tx, -1, last, p + "tx", problems);
    read_int(*uart, "rx", m.uart.rx, -1, last, p + "rx", problems);
    read_int(*uart, "dtr", m.uart.dtr, -1, last, p + "dtr", problems);
    read_int(*uart, "dcd", m.uart.dcd, -1, last, p + "dcd", problems);
    read_int(*uart, "ri", m.uart.ri, -1, last, p + "ri", problems);
    read_int(*uart, "cts", m.uart.cts, -1, last, p + "cts", problems);
    read_int(*uart, "dsr", m.uart.dsr, -1, last, p + "dsr", problems);
    read_bool(*uart, "rs232_inverted", m.uart.rs232_inverted, p + "rs232_inverted", problems);
  } else if (machine.get("uart") != nullptr) bad(problems, prefix + "uart", "invalid");
  if (const json::Value* lamps = machine.get("lamps"); lamps != nullptr && lamps->is_object()) {
    const std::string p = prefix + "lamps.";
    read_int(*lamps, "home_x", m.lamps.home_x, -1, last, p + "home_x", problems);
    read_int(*lamps, "home_y", m.lamps.home_y, -1, last, p + "home_y", problems);
    read_int(*lamps, "home_z", m.lamps.home_z, -1, last, p + "home_z", problems);
    read_int(*lamps, "enable", m.lamps.enable, -1, last, p + "enable", problems);
    read_int(*lamps, "tool", m.lamps.tool, -1, last, p + "tool", problems);
    read_bool(*lamps, "active_low", m.lamps.active_low, p + "active_low", problems);
  } else if (machine.get("lamps") != nullptr) bad(problems, prefix + "lamps", "invalid");
  if (const json::Value* spindle = machine.get("spindle"); spindle != nullptr && spindle->is_object()) {
    const std::string p = prefix + "spindle.";
    read_int(*spindle, "max_rpm", m.spindle.max_rpm, 0, 65535, p + "max_rpm", problems);
    read_int(*spindle, "pwm_pin", m.spindle.pwm_pin, -1, last, p + "pwm_pin", problems);
    read_int(*spindle, "pwm_hz", m.spindle.pwm_hz, 1, 1000000, p + "pwm_hz", problems);
    read_bool(*spindle, "pwm_inverted", m.spindle.pwm_inverted, p + "pwm_inverted", problems);
    read_int(*spindle, "fwd_pin", m.spindle.fwd_pin, -1, last, p + "fwd_pin", problems);
    read_int(*spindle, "rev_pin", m.spindle.rev_pin, -1, last, p + "rev_pin", problems);
    read_bool(*spindle, "dir_single", m.spindle.dir_single, p + "dir_single", problems);
    read_bool(*spindle, "outputs_active_low", m.spindle.outputs_active_low, p + "outputs_active_low", problems);
    read_int(*spindle, "reverse_delay_ms", m.spindle.reverse_delay_ms, 0, 3600000, p + "reverse_delay_ms", problems);
    read_int(*spindle, "boot_settle_ms", m.spindle.boot_settle_ms, 0, 600000, p + "boot_settle_ms", problems);
    if (spindle->get("drive") != nullptr && !read_choice<SpindleDrive>(*spindle, "drive", {{"analog", SpindleDrive::kAnalog}, {"modbus", SpindleDrive::kModbus}}, m.spindle.drive)) bad(problems, p + "drive", "invalid");
  } else if (machine.get("spindle") != nullptr) bad(problems, prefix + "spindle", "invalid");
  if (const json::Value* rs485 = machine.get("rs485"); rs485 != nullptr && rs485->is_object()) {
    const std::string p = prefix + "rs485.";
    read_int(*rs485, "tx", m.rs485.tx, -1, last, p + "tx", problems);
    read_int(*rs485, "rx", m.rs485.rx, -1, last, p + "rx", problems);
    read_int(*rs485, "de", m.rs485.de, -1, last, p + "de", problems);
    read_int(*rs485, "baud", m.rs485.baud, 1200, 115200, p + "baud", problems);
  } else if (machine.get("rs485") != nullptr) bad(problems, prefix + "rs485", "invalid");
  if (const json::Value* vfd = machine.get("vfd"); vfd != nullptr && vfd->is_object()) {
    const std::string p = prefix + "vfd.";
    read_int(*vfd, "slave", m.vfd.slave, 1, 247, p + "slave", problems);
    read_int(*vfd, "max_hz", m.vfd.max_hz, 1, 1000, p + "max_hz", problems);
    read_int(*vfd, "reply_timeout_ms", m.vfd.reply_timeout_ms, 20, 5000, p + "reply_timeout_ms", problems);
    read_int(*vfd, "tries", m.vfd.tries, 1, 10, p + "tries", problems);
    read_int(*vfd, "poll_ms", m.vfd.poll_ms, 0, 60000, p + "poll_ms", problems);
    read_bool(*vfd, "frames_confirmed", m.vfd.frames_confirmed, p + "frames_confirmed", problems);
    read_int(*vfd, "fn_control", m.vfd.fn_control, 0, 255, p + "fn_control", problems);
    read_int(*vfd, "fn_read", m.vfd.fn_read, 0, 255, p + "fn_read", problems);
    read_int(*vfd, "fn_frequency", m.vfd.fn_frequency, 0, 255, p + "fn_frequency", problems);
    read_int(*vfd, "run_forward", m.vfd.run_forward, 0, 255, p + "run_forward", problems);
    read_int(*vfd, "run_reverse", m.vfd.run_reverse, 0, 255, p + "run_reverse", problems);
    read_int(*vfd, "stop", m.vfd.stop, 0, 255, p + "stop", problems);
    read_int(*vfd, "read_frequency", m.vfd.read_frequency, 0, 255, p + "read_frequency", problems);
  } else if (machine.get("vfd") != nullptr) bad(problems, prefix + "vfd", "invalid");
  if (const json::Value* estop = machine.get("estop"); estop != nullptr && estop->is_object()) {
    const std::string p = prefix + "estop.";
    read_bool(*estop, "enabled", m.estop.enabled, p + "enabled", problems);
    read_int(*estop, "pin", m.estop.pin, -1, last, p + "pin", problems);
    read_bool(*estop, "active_low", m.estop.active_low, p + "active_low", problems);
    read_int(*estop, "release_ms", m.estop.release_ms, 0, 5000, p + "release_ms", problems);
  } else if (machine.get("estop") != nullptr) bad(problems, prefix + "estop", "invalid");
  if (const json::Value* check = machine.get("selfcheck"); check != nullptr && check->is_object()) {
    const std::string p = prefix + "selfcheck.";
    read_bool(*check, "enabled", m.selfcheck.enabled, p + "enabled", problems);
    read_int(*check, "queue_percent", m.selfcheck.queue_percent, 50, 100, p + "queue_percent", problems);
    read_int(*check, "idle_ms_max", m.selfcheck.idle_ms_max, 200, 60000, p + "idle_ms_max", problems);
    read_int(*check, "grace_s", m.selfcheck.grace_s, 0, 600, p + "grace_s", problems);
  } else if (machine.get("selfcheck") != nullptr) bad(problems, prefix + "selfcheck", "invalid");
  if (const json::Value* update = machine.get("update"); update != nullptr && update->is_object()) {
    read_bool(*update, "allow_unsigned_upload", m.update.allow_unsigned_upload, prefix + "update.allow_unsigned_upload", problems);
    read_bool(*update, "server_enabled", m.update.server_enabled, prefix + "update.server_enabled", problems);
    read_secret(*update, "server_key", m.update.server_key, prefix + "update.server_key", problems);
  } else if (machine.get("update") != nullptr) bad(problems, prefix + "update", "invalid");
}

// Applies the members present in `document` on top of `s`; whatever the document omits stays as it was. The result is checked with validate(): read_settings() only reports a member of the
// wrong type or size.
inline void read_settings(const json::Value& document, Settings& s, Problems& problems) {
  if (!document.is_object()) { detail::bad(problems, "", "invalid"); return; }
  node_read(document, s, problems);
  if (const json::Value* machine = document.get("machine"); machine != nullptr) machine_read(*machine, s.machine, problems);
}

// ---- checking ------------------------------------------------------------------------------------------------------------------

// What a link token may be: 8 to 64 printable characters (it travels in the first frame of the link).
inline bool token_is_valid(std::string_view token) {
  if (token.size() < 8 || token.size() > kMaxPasswordText) return false;
  for (const char c : token) if (c < 0x20 || c > 0x7E) return false;
  return true;
}

inline void machine_validate(const MachineSettings& m, Problems& problems, const std::string& prefix = "machine.") {
  using detail::bad;
  if (!m.update.server_key.empty() && !server_update::valid_key(m.update.server_key)) bad(problems, prefix + "update.server_key", "invalid");
  // the link
  if (m.link.port < 1024 || m.link.port > 65535) bad(problems, prefix + "link.port", "range");
  if (!m.link.token.empty() && !token_is_valid(m.link.token)) bad(problems, prefix + "link.token", m.link.token.size() < 8 ? "too_short" : "invalid");
  if (m.link.idle_ms < 200 || m.link.idle_ms > 60000) bad(problems, prefix + "link.idle_ms", "range");
  if (m.link.hello_timeout_ms < 1000 || m.link.hello_timeout_ms > 60000) bad(problems, prefix + "link.hello_timeout_ms", "range");
  if (m.link.max_bad_hellos < 0 || m.link.max_bad_hellos > 100) bad(problems, prefix + "link.max_bad_hellos", "range");
  if (m.link.queue_bytes < 1024 || m.link.queue_bytes > 4194304) bad(problems, prefix + "link.queue_bytes", "range");
  if (m.link.max_drain_s < 10 || m.link.max_drain_s > 3600) bad(problems, prefix + "link.max_drain_s", "range");
  if (m.link.brake_free_tries != 0 && (m.link.brake_first_wait_ms < 100 || m.link.brake_max_wait_ms < m.link.brake_first_wait_ms)) bad(problems, prefix + "link.brake_first_wait_ms", "range");

  // the pins: reserved ones (flash, PSRAM, USB, the Ethernet chip) are refused, the boot ones are allowed, and no pin may do two jobs
  detail::PinClaims claims;
  const auto claim = [&](int gpio, const char* who, const std::string& path) {
    if (gpio < 0) return;
    if (!board::assignable(gpio)) { bad(problems, path, "reserved"); return; }
    if (!claims.claim(gpio, who)) bad(problems, path, "conflict");
  };
  if (m.uart.tx < 0) bad(problems, prefix + "uart.tx", "required"); else claim(m.uart.tx, "uart.tx", prefix + "uart.tx");
  claim(m.uart.rx, "uart.rx", prefix + "uart.rx");   // -1: nothing is wired to receive (the control unit sends nothing on the data line)
  claim(m.uart.dtr, "uart.dtr", prefix + "uart.dtr");
  claim(m.uart.dcd, "uart.dcd", prefix + "uart.dcd");
  claim(m.uart.ri, "uart.ri", prefix + "uart.ri");
  claim(m.uart.cts, "uart.cts", prefix + "uart.cts");
  claim(m.uart.dsr, "uart.dsr", prefix + "uart.dsr");
  claim(m.lamps.home_x, "lamps.home_x", prefix + "lamps.home_x");
  claim(m.lamps.home_y, "lamps.home_y", prefix + "lamps.home_y");
  claim(m.lamps.home_z, "lamps.home_z", prefix + "lamps.home_z");
  claim(m.lamps.enable, "lamps.enable", prefix + "lamps.enable");
  claim(m.lamps.tool, "lamps.tool", prefix + "lamps.tool");
  // the emergency stop: with no pin there is nothing to read
  if (m.estop.enabled) {
    if (m.estop.pin < 0) bad(problems, prefix + "estop.pin", "required"); else claim(m.estop.pin, "estop.pin", prefix + "estop.pin");
  }
  // the spindle: with no top speed there is no spindle output and its pins are free
  if (m.spindle.max_rpm > 0 && m.spindle.drive == SpindleDrive::kAnalog) {
    if (m.spindle.pwm_pin < 0) bad(problems, prefix + "spindle.pwm_pin", "required"); else claim(m.spindle.pwm_pin, "spindle.pwm_pin", prefix + "spindle.pwm_pin");
    claim(m.spindle.fwd_pin, "spindle.fwd_pin", prefix + "spindle.fwd_pin");
    claim(m.spindle.rev_pin, "spindle.rev_pin", prefix + "spindle.rev_pin");
    if (m.spindle.pwm_hz < 100 || m.spindle.pwm_hz > 40000) bad(problems, prefix + "spindle.pwm_hz", "range");
  }
  // the spindle drive on the RS-485 line needs its three pins; nothing of it is checked while the drive is the analog one
  if (m.spindle.drive == SpindleDrive::kModbus) {
    // a stop that reads as a run order would start the spindle where it has to stop
    if (m.vfd.stop == m.vfd.run_forward || m.vfd.stop == m.vfd.run_reverse) bad(problems, prefix + "vfd.stop", "conflict");
    // and one code for both directions would turn the spindle the wrong way
    if (m.vfd.run_forward == m.vfd.run_reverse) bad(problems, prefix + "vfd.run_reverse", "conflict");
    if (m.spindle.max_rpm <= 0) bad(problems, prefix + "spindle.max_rpm", "required");
    const std::pair<int, const char*> line[] = {{m.rs485.tx, "tx"}, {m.rs485.rx, "rx"}, {m.rs485.de, "de"}};
    for (const auto& pin : line) {
      const std::string path = prefix + "rs485." + pin.second;
      if (pin.first < 0) bad(problems, path, "required"); else claim(pin.first, path.c_str(), path);
    }
  }
  if (m.spindle.reverse_delay_ms < 0 || m.spindle.reverse_delay_ms > 60000) bad(problems, prefix + "spindle.reverse_delay_ms", "range");
}

// The pins the settings give to the machine that the board offers with a warning (a P4 node that gives GPIO24/25 away loses its native USB console). A warning is not a problem: the settings
// are valid and are applied; the node says it in the log and the panel may show it. The code is the board's own ("usb_console").
inline Problems machine_warnings(const MachineSettings& m, const std::string& prefix = "machine.") {
  Problems warnings;
  const auto look = [&](int gpio, const std::string& path) {
    if (gpio < 0 || !board::assignable(gpio)) return;
    const std::string code = board::pin_warning(gpio);
    if (!code.empty()) warnings.push_back({path, code});
  };
  look(m.uart.tx, prefix + "uart.tx"); look(m.uart.rx, prefix + "uart.rx"); look(m.uart.dtr, prefix + "uart.dtr"); look(m.uart.dcd, prefix + "uart.dcd");
  look(m.uart.ri, prefix + "uart.ri"); look(m.uart.cts, prefix + "uart.cts"); look(m.uart.dsr, prefix + "uart.dsr");
  look(m.lamps.home_x, prefix + "lamps.home_x"); look(m.lamps.home_y, prefix + "lamps.home_y"); look(m.lamps.home_z, prefix + "lamps.home_z");
  look(m.lamps.enable, prefix + "lamps.enable"); look(m.lamps.tool, prefix + "lamps.tool");
  if (m.estop.enabled) look(m.estop.pin, prefix + "estop.pin");
  if (m.spindle.max_rpm > 0 && m.spindle.drive == SpindleDrive::kAnalog) {
    look(m.spindle.pwm_pin, prefix + "spindle.pwm_pin"); look(m.spindle.fwd_pin, prefix + "spindle.fwd_pin"); look(m.spindle.rev_pin, prefix + "spindle.rev_pin");
  }
  if (m.spindle.drive == SpindleDrive::kModbus) { look(m.rs485.tx, prefix + "rs485.tx"); look(m.rs485.rx, prefix + "rs485.rx"); look(m.rs485.de, prefix + "rs485.de"); }
  return warnings;
}

inline Problems validate(const Settings& s) {
  Problems problems;
  node_validate(s, problems);
  machine_validate(s.machine, problems);
  // a chip with no radio has no Wi-Fi to join and no access point to open
  if (!board::kHasWifi) {
    if (s.uplink == Uplink::kWifi) detail::bad(problems, "uplink", "not_available");
    if (s.ap.enabled) detail::bad(problems, "ap.enabled", "not_available");
    if (s.sta.enabled) detail::bad(problems, "sta.enabled", "not_available");
  }
  return problems;
}

// ---- writing -------------------------------------------------------------------------------------------------------------------

// The members of the `machine` object (without the braces' owner: the caller opens the object). `secrets`: true writes the token (for flash storage); false replaces it with a "token_set" flag.
inline void machine_write(json::Writer& w, const MachineSettings& m, bool secrets) {
  w.key("pinout").begin_object().field("enabled", m.pinout.enabled).end_object();
  w.key("stop").begin_object().field("drop_tx_fifo", m.stop.drop_tx_fifo).field("safe_state_on_restart", m.stop.safe_state_on_restart).end_object();
  w.key("link").begin_object().field("port", m.link.port);
  if (secrets) w.field("token", m.link.token); else w.field("token_set", !m.link.token.empty());
  w.field("allow_open", m.link.allow_open).field("allow_plain_token", m.link.allow_plain_token).field("idle_ms", m.link.idle_ms).field("hello_timeout_ms", m.link.hello_timeout_ms)
      .field("max_bad_hellos", m.link.max_bad_hellos).field("queue_bytes", m.link.queue_bytes)
      .field("finish_on_loss", m.link.finish_on_loss).field("max_drain_s", m.link.max_drain_s).field("brake_free_tries", m.link.brake_free_tries)
      .field("brake_first_wait_ms", m.link.brake_first_wait_ms).field("brake_max_wait_ms", m.link.brake_max_wait_ms).end_object();
  w.key("uart").begin_object().field("tx", m.uart.tx).field("rx", m.uart.rx).field("dtr", m.uart.dtr).field("dcd", m.uart.dcd).field("ri", m.uart.ri)
      .field("cts", m.uart.cts).field("dsr", m.uart.dsr).field("rs232_inverted", m.uart.rs232_inverted).end_object();
  w.key("lamps").begin_object().field("home_x", m.lamps.home_x).field("home_y", m.lamps.home_y).field("home_z", m.lamps.home_z).field("enable", m.lamps.enable)
      .field("tool", m.lamps.tool).field("active_low", m.lamps.active_low).end_object();
  w.key("spindle").begin_object().field("max_rpm", m.spindle.max_rpm).field("pwm_pin", m.spindle.pwm_pin).field("pwm_hz", m.spindle.pwm_hz).field("pwm_inverted", m.spindle.pwm_inverted)
      .field("fwd_pin", m.spindle.fwd_pin).field("rev_pin", m.spindle.rev_pin).field("dir_single", m.spindle.dir_single).field("outputs_active_low", m.spindle.outputs_active_low)
      .field("reverse_delay_ms", m.spindle.reverse_delay_ms).field("drive", to_text(m.spindle.drive)).field("boot_settle_ms", m.spindle.boot_settle_ms).end_object();
  w.key("rs485").begin_object().field("tx", m.rs485.tx).field("rx", m.rs485.rx).field("de", m.rs485.de).field("baud", m.rs485.baud).end_object();
  w.key("vfd").begin_object().field("slave", m.vfd.slave).field("max_hz", m.vfd.max_hz).field("reply_timeout_ms", m.vfd.reply_timeout_ms).field("tries", m.vfd.tries)
      .field("poll_ms", m.vfd.poll_ms).field("frames_confirmed", m.vfd.frames_confirmed).field("fn_control", m.vfd.fn_control).field("fn_read", m.vfd.fn_read)
      .field("fn_frequency", m.vfd.fn_frequency).field("run_forward", m.vfd.run_forward).field("run_reverse", m.vfd.run_reverse).field("stop", m.vfd.stop)
      .field("read_frequency", m.vfd.read_frequency).end_object();
  w.key("estop").begin_object().field("enabled", m.estop.enabled).field("pin", m.estop.pin).field("active_low", m.estop.active_low).field("release_ms", m.estop.release_ms).end_object();
  w.key("selfcheck").begin_object().field("enabled", m.selfcheck.enabled).field("queue_percent", m.selfcheck.queue_percent).field("idle_ms_max", m.selfcheck.idle_ms_max)
      .field("grace_s", m.selfcheck.grace_s).end_object();
  w.key("update").begin_object().field("allow_unsigned_upload", m.update.allow_unsigned_upload).field("server_enabled", m.update.server_enabled);
  if (secrets) w.field("server_key", m.update.server_key); else w.field("server_key_set", !m.update.server_key.empty());
  w.end_object();
}

// The `machine` object on its own, as GET /api/v1/machine answers it (never with the token) or as flash keeps it (with it).
inline std::string machine_to_json(const MachineSettings& m, bool secrets) {
  json::Writer w;
  w.begin_object();
  machine_write(w, m, secrets);
  w.end_object();
  return w.str();
}

// `secrets`: true writes the passwords and the token (for flash storage); false replaces them with "password_set" / "token_set" flags (for the panel).
inline std::string to_json(const Settings& s, bool secrets) {
  json::Writer w;
  w.begin_object();
  node_write_head(w, s, secrets);
  w.key("machine").begin_object();
  machine_write(w, s.machine, secrets);
  w.end_object();
  node_write_tail(w, s);
  w.end_object();
  return w.str();
}

// Reads a stored or received document on top of `base` and checks the result. Nothing is applied unless `problems` stays empty.
inline bool load(std::string_view text, const Settings& base, Settings& out, Problems& problems) {
  json::Value document;
  if (!json::parse(text, document)) { problems.push_back({"", "not_json"}); return false; }
  out = base;
  read_settings(document, out, problems);
  if (problems.empty()) problems = validate(out);
  return problems.empty();
}

// ---- what a change needs ---------------------------------------------------------------------------------------------------------------

// Blanks the settings that are applied as soon as they are saved, so that two sets of settings that differ only in those need no restart: the display name, the language, the time zone
// and what the control link reads at every connection (the token, open control, the idle time, the time to say Hello, the wrong Hellos allowed and the settling time between spindle directions). Everything else - the port, the pins, the
// queue, the speed scale - is taken when the node starts.
inline void clear_live_settings(Settings& s) {
  s.node_name.clear();
  s.language = "en";
  s.time.zone.clear();
  s.machine.link.token.clear();
  s.machine.link.allow_open = false;
  s.machine.link.allow_plain_token = false;
  s.machine.link.idle_ms = 0;
  s.machine.link.hello_timeout_ms = 0;
  s.machine.link.max_bad_hellos = 0;
  s.machine.link.finish_on_loss = false;
  s.machine.link.max_drain_s = 0;
  s.machine.spindle.reverse_delay_ms = 0;
  s.machine.selfcheck = SelfCheckSetting{};   // judged at every status request
  s.machine.update = UpdateSetting{};         // read at every upload
}

}  // namespace eh3d::config
