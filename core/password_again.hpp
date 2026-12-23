// =============================================================================
// EH3D-NODE-BUNGARD - core/password_again.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-BUNGARD - what done in the panel asks for the password again, and the limit on wrong passwords that this question shares with the sign-in.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
//
// An open session is not enough to change what protects the machine, to create a user, to set a password, to make an administrator or to reset the node: the node asks for the password of the person signed in and checks it itself.
// Wrong passwords are counted in the same places as those of the sign-in, so guessing here is slowed down exactly as guessing there. Every other setting is saved as before.
// The password is only compared: it is never stored and never written to the log. Nothing here touches hardware, so all of it is tested on a computer.
#pragma once
#include <cstdint>
#include <string_view>

#include "auth.hpp"
#include "node_config.hpp"

namespace eh3d::password_again {

// The member of the request's body that carries the password.
constexpr const char* kField = "password_again";

// True when saving `after` over `before` needs the password. The values are compared: the panel sends whole sections, so a member that is merely present means nothing.
//
// What asks is whatever can undo a protection: the stop input, the master switch and the wiring of the pins, the spindle and its drive, and what stops the machine when the program is
// gone or keeps strangers from the link. A value or a wire asks on any change. A switch that only loosens (open control, the token in the clear, finishing alone, unsigned firmware)
// asks to be switched on: switching it off only makes the node safer.
inline bool needed(const config::Settings& before, const config::Settings& after) {
  const config::MachineSettings &b = before.machine, &a = after.machine;
  const auto on = [](bool was, bool is) { return is && !was; };
  if (a.estop.enabled != b.estop.enabled || a.estop.pin != b.estop.pin || a.estop.active_low != b.estop.active_low || a.estop.release_ms != b.estop.release_ms) return true;
  if (a.pinout.enabled != b.pinout.enabled) return true;
  if (a.uart.tx != b.uart.tx || a.uart.rx != b.uart.rx || a.uart.dtr != b.uart.dtr || a.uart.dcd != b.uart.dcd || a.uart.ri != b.uart.ri || a.uart.cts != b.uart.cts ||
      a.uart.dsr != b.uart.dsr || a.uart.rs232_inverted != b.uart.rs232_inverted) return true;
  if (a.lamps.home_x != b.lamps.home_x || a.lamps.home_y != b.lamps.home_y || a.lamps.home_z != b.lamps.home_z || a.lamps.enable != b.lamps.enable || a.lamps.tool != b.lamps.tool ||
      a.lamps.active_low != b.lamps.active_low) return true;
  const auto &s = a.spindle, &t = b.spindle;
  if (s.max_rpm != t.max_rpm || s.pwm_pin != t.pwm_pin || s.pwm_hz != t.pwm_hz || s.pwm_inverted != t.pwm_inverted || s.fwd_pin != t.fwd_pin || s.rev_pin != t.rev_pin ||
      s.dir_single != t.dir_single || s.outputs_active_low != t.outputs_active_low || s.reverse_delay_ms != t.reverse_delay_ms || s.drive != t.drive || s.boot_settle_ms != t.boot_settle_ms) return true;
  if (a.rs485.tx != b.rs485.tx || a.rs485.rx != b.rs485.rx || a.rs485.de != b.rs485.de || a.rs485.baud != b.rs485.baud) return true;
  const auto &v = a.vfd, &w = b.vfd;
  if (v.slave != w.slave || v.max_hz != w.max_hz || v.reply_timeout_ms != w.reply_timeout_ms || v.tries != w.tries || v.frames_confirmed != w.frames_confirmed || v.fn_control != w.fn_control ||
      v.fn_read != w.fn_read || v.fn_frequency != w.fn_frequency || v.run_forward != w.run_forward || v.run_reverse != w.run_reverse || v.stop != w.stop || v.read_frequency != w.read_frequency) return true;
  if (a.link.idle_ms != b.link.idle_ms || a.link.max_drain_s != b.link.max_drain_s || a.link.max_bad_hellos != b.link.max_bad_hellos || a.link.brake_free_tries != b.link.brake_free_tries ||
      a.link.brake_first_wait_ms != b.link.brake_first_wait_ms || a.link.brake_max_wait_ms != b.link.brake_max_wait_ms) return true;
  return on(b.link.allow_open, a.link.allow_open) || on(b.link.allow_plain_token, a.link.allow_plain_token) || on(b.link.finish_on_loss, a.link.finish_on_loss) ||
         on(before.machine.update.allow_unsigned_upload, after.machine.update.allow_unsigned_upload);
}

// The users: a new one (an empty `role` here when the request names none), a new password for anybody and making somebody an administrator ask; taking a right away does not.
inline bool needed_for_user(std::string_view role, std::string_view new_password) { return role == "admin" || !new_password.empty(); }

// The limit of the sign-in, asked before a password is looked at. `known` is true for a place this person signed in from lately, where a block of the person does not apply.
struct Wait {
  bool blocked = false;   // this address, or this person, has too many wrong passwords
  bool minute = false;    // the node as a whole has seen too many this minute
  unsigned seconds = 0;
};

inline Wait before_try(const auth::LoginThrottle& by_address, const auth::LoginThrottle& by_person, bool known, std::uint32_t source, std::uint32_t person, std::uint64_t now_ms) {
  Wait wait;
  const bool address_ok = by_address.allowed(source, now_ms), person_ok = known || by_person.allowed(person, now_ms);
  if (!address_ok || !person_ok) {
    const unsigned a = address_ok ? 0u : by_address.wait_s(source, now_ms), p = person_ok ? 0u : by_person.wait_s(person, now_ms);
    wait.blocked = true;
    wait.seconds = a > p ? a : p;
  } else if (!by_address.minute_allowed(now_ms)) {
    wait.minute = true;
    wait.seconds = by_address.minute_wait_s(now_ms);
  }
  return wait;
}

inline void after_try(auth::LoginThrottle& by_address, auth::LoginThrottle& by_person, std::uint32_t source, std::uint32_t person, std::uint64_t now_ms, bool right) {
  if (right) {
    by_address.success(source);
    by_person.success(person);
    return;
  }
  by_address.failure(source, now_ms);
  by_address.minute_failure(now_ms);
  by_person.failure(person, now_ms);
}

}  // namespace eh3d::password_again
