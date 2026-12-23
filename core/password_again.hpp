// =============================================================================
// EH3D-NODE-BUNGARD - core/password_again.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-BUNGARD - which changes of the settings made in the panel ask for the password again, and the limit on wrong passwords that this question shares with the sign-in.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
//
// An open session is not enough to change the physical stop input, or to accept unsigned firmware: the node asks for the password of the person signed in and checks it itself.
// Wrong passwords are counted in the same places as those of the sign-in, so guessing here is slowed down exactly as guessing there. Every other setting is saved as before.
// The password is only compared: it is never stored and never written to the log. Nothing here touches hardware, so all of it is tested on a computer.
#pragma once
#include <cstdint>

#include "auth.hpp"
#include "node_config.hpp"

namespace eh3d::password_again {

// The member of the request's body that carries the password.
constexpr const char* kField = "password_again";

// True when saving `after` over `before` needs the password. The values are compared: the panel sends whole sections, so a member that is merely present means nothing.
inline bool needed(const config::Settings& before, const config::Settings& after) {
  const auto &b = before.machine.estop, &a = after.machine.estop;
  if (a.enabled != b.enabled || a.pin != b.pin || a.active_low != b.active_low || a.release_ms != b.release_ms) return true;
  return after.machine.update.allow_unsigned_upload && !before.machine.update.allow_unsigned_upload;   // switching it off only makes the node safer
}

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
