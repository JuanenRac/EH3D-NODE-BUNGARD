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
#include <string>
#include <vector>

#include <atomic>
#include <cstddef>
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

// The stop input as the task of the stop tells it to the task of the link. The level alone is not enough: the link can be held up for longer than a button is pressed, so a press is also
// remembered until the link has carried it out, even when the button has been let go by then.
class StopInput {
 public:
  void set(bool pressed) {
    if (!pressed) level_ = false;
    else if (!level_.exchange(true)) pressed_since_ = true;
  }
  bool level() const { return level_; }
  bool pending() const { return pressed_since_; }
  bool take() { return pressed_since_.exchange(false); }  // true once for each press

 private:
  std::atomic<bool> level_{false}, pressed_since_{false};
};

// What the link does with the input before it takes a frame of the program: a press it has not carried out stops the session first.
template <class Session>
void apply_stop(StopInput& input, Session& session) {
  if (input.take()) session.on_estop(true);
  session.on_estop(input.level());
}

// What the link does with the panel's stop button before it takes a frame of the program: the frames that arrived behind the button are not obeyed, and the program is told.
template <class Session>
void apply_panel_stop(std::atomic<bool>& requested, Session& session) {
  if (requested.exchange(false)) session.panel_stop();
}

// The brake on wrong tokens by address, so that somebody who guesses from one computer does not make the program on another one wait. Behind them a softer count for every address together
// (four times the free tries, never more than ten seconds of wait) slows down a guesser who changes address. One client at a time: not thread safe.
class AddressBrakes {
 public:
  static constexpr std::size_t kSlots = 8;
  static constexpr std::uint32_t kEverybodyMaxWaitMs = 10000;

  AddressBrakes() = default;
  AddressBrakes(std::uint32_t free_tries, std::uint32_t first_wait_ms, std::uint32_t max_wait_ms)
      : fresh_(free_tries, first_wait_ms, max_wait_ms),
        everybody_(free_tries * 4, first_wait_ms < kEverybodyMaxWaitMs ? first_wait_ms : kEverybodyMaxWaitMs, max_wait_ms < kEverybodyMaxWaitMs ? max_wait_ms : kEverybodyMaxWaitMs) {
    for (Slot& slot : slots_) slot.brake = fresh_;
  }

  // The brake of `address`; a new address takes the slot that was used longest ago, a locked one only when every slot is locked.
  TokenBrake& of(std::uint32_t address, std::uint32_t now_ms) {
    Slot* oldest = nullptr;
    for (Slot& slot : slots_) {
      if (slot.used != 0 && slot.address == address) {
        slot.used = ++turn_;
        return slot.brake;
      }
      if (oldest == nullptr || (oldest->brake.locked(now_ms) && !slot.brake.locked(now_ms)) || (oldest->brake.locked(now_ms) == slot.brake.locked(now_ms) && slot.used < oldest->used)) oldest = &slot;
    }
    oldest->address = address;
    oldest->brake = fresh_;
    oldest->used = ++turn_;
    return oldest->brake;
  }

  TokenBrake& everybody() { return everybody_; }

  // Whether anybody is locked out now (what the panel shows).
  bool locked(std::uint32_t now_ms) const {
    for (const Slot& slot : slots_)
      if (slot.used != 0 && slot.brake.locked(now_ms)) return true;
    return everybody_.locked(now_ms);
  }

 private:
  struct Slot {
    std::uint32_t address = 0;
    std::uint64_t used = 0;
    TokenBrake brake;
  };
  TokenBrake fresh_, everybody_;
  Slot slots_[kSlots];
  std::uint64_t turn_ = 0;
};

inline AddressBrakes address_brakes_from(const config::LinkSetting& link) {
  return AddressBrakes(static_cast<std::uint32_t>(link.brake_free_tries), static_cast<std::uint32_t>(link.brake_first_wait_ms), static_cast<std::uint32_t>(link.brake_max_wait_ms));
}

// Watches whether the node can be reached, for as long as it runs: true once the node has been out of reach for `after_s` seconds in a row (at the start or later).
class RescueWatch {
 public:
  explicit RescueWatch(std::uint32_t after_s) : after_s_(after_s) {}
  bool update(bool reachable, std::uint32_t passed_s) {
    lost_s_ = reachable ? 0 : lost_s_ + passed_s;
    return lost_s_ >= after_s_;
  }

 private:
  std::uint32_t after_s_, lost_s_ = 0;
};

// Whether a new image has been reached well enough to be confirmed: an address of the network, or an access point the settings ask for. The rescue access point does not count: it is
// what a node opens when its own network does not work.
inline bool image_is_reachable(bool has_ip, bool ap_active, bool ap_is_rescue) { return has_ip || (ap_active && !ap_is_rescue); }

// The tasks that drive the machine: with one of them hung, nobody can be trusted to stop it or to say that it is armed, so the guard stops it itself and does not wait to restart.
inline bool drives_the_machine(const std::vector<std::string>& tasks) {
  for (const std::string& name : tasks) {
    if (name == "eh3d-link" || name == "eh3d-uart-tx" || name == "eh3d-estop" || name == "eh3d-vfd") return true;
  }
  return false;
}

}  // namespace eh3d::bungard
