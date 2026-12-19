// =============================================================================
// EH3D-NODE-BUNGARD - core/node_wiring.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-BUNGARD - what the firmware builds from the settings and the little rules it uses to connect the parts of the node, with no hardware.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
//
// The pieces (the brake on wrong tokens, the emergency-stop input, the spindle drive on the RS-485 line) have their own rules and tests; the firmware files only call them. What is
// left in between is written here so that it is tested on a computer too: how the settings become each piece, and when a stop that nobody is connected to hear must be carried out.
#pragma once

#include <cstdint>

#include "estop_input.hpp"
#include "node_config.hpp"
#include "token_brake.hpp"
#include "vfd_huanyang.hpp"

namespace eh3d::bungard {

// The brake of the settings (machine.link.brake_*); 0 free tries is no brake.
inline TokenBrake brake_from(const config::LinkSetting& link) {
  return TokenBrake(static_cast<std::uint32_t>(link.brake_free_tries), static_cast<std::uint32_t>(link.brake_first_wait_ms), static_cast<std::uint32_t>(link.brake_max_wait_ms));
}

inline EstopSettings estop_from(const config::EstopSetting& estop) {
  EstopSettings s;
  s.enabled = estop.enabled && estop.pin >= 0;
  s.active_low = estop.active_low;
  s.release_ms = static_cast<std::uint32_t>(estop.release_ms);
  return s;
}

// The spindle drive on the line: the speed scale is the spindle's own (spindle.max_rpm at vfd.max_hz).
inline vfd::VfdSettings vfd_from(const config::MachineSettings& m) {
  vfd::VfdSettings s;
  s.slave = static_cast<std::uint8_t>(m.vfd.slave);
  s.max_rpm = static_cast<std::uint32_t>(m.spindle.max_rpm);
  s.max_hz = static_cast<std::uint32_t>(m.vfd.max_hz);
  s.reply_timeout_ms = static_cast<std::uint32_t>(m.vfd.reply_timeout_ms);
  s.tries = static_cast<std::uint32_t>(m.vfd.tries);
  s.poll_ms = static_cast<std::uint32_t>(m.vfd.poll_ms);
  const auto byte = [](int v) { return static_cast<std::uint8_t>(v); };
  s.codes = {byte(m.vfd.fn_control), byte(m.vfd.fn_read), byte(m.vfd.fn_frequency), byte(m.vfd.run_forward), byte(m.vfd.run_reverse), byte(m.vfd.stop), byte(m.vfd.read_frequency)};
  return s;
}

// With nobody connected nothing of the session is there to stop the machine, so the link's own loop must do it, once, the moment a stop starts: the emergency-stop input being pressed or a
// new image being written. `update` says whether a stop has just begun; it is true once per press and again after the stop has been released.
class StopEdge {
 public:
  bool update(bool estop_pressed, bool image_being_written) {
    const bool now = estop_pressed || image_being_written;
    const bool begun = now && !active_;
    active_ = now;
    return begun;
  }
  bool active() const { return active_; }

 private:
  bool active_ = false;
};

}  // namespace eh3d::bungard
