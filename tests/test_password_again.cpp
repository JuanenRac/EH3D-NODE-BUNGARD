// =============================================================================
// EH3D-NODE-BUNGARD - tests/test_password_again.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-BUNGARD - tests of core/password_again.hpp: which changes of the settings ask for the password again, and the limit shared with the sign-in.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include <cstdio>
#include <string>

#include "../core/password_again.hpp"

namespace password_again = eh3d::password_again;
namespace auth = eh3d::auth;

namespace {
int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

using eh3d::config::Settings;

void what_asks_for_the_password() {
  Settings base = eh3d::config::default_settings("aabbcc");
  base.sta.enabled = true; base.sta.ssid = "home"; base.sta.password = "home-password";   // a node needs a network to be valid
  CHECK(!password_again::needed(base, base));
  Settings s = base;
  s.machine.estop.enabled = !s.machine.estop.enabled; CHECK(password_again::needed(base, s));
  s = base; s.machine.estop.pin = 4; CHECK(password_again::needed(base, s));
  s = base; s.machine.estop.active_low = !s.machine.estop.active_low; CHECK(password_again::needed(base, s));
  s = base; s.machine.estop.release_ms += 1; CHECK(password_again::needed(base, s));
  s = base; s.machine.update.allow_unsigned_upload = true;
  CHECK(password_again::needed(base, s));
  CHECK(!password_again::needed(s, s));
  CHECK(!password_again::needed(s, base));   // switching it off asks nothing
  s = base; s.node_name = "other"; s.machine.spindle.max_rpm += 1; s.machine.link.allow_open = !s.machine.link.allow_open;
  CHECK(!password_again::needed(base, s));   // every other setting is saved as before

  // through the document the panel sends: the same values resent ask nothing, a changed one does, and the password in the document is not a setting
  Settings out;
  eh3d::config::Problems problems;
  CHECK(eh3d::config::load(eh3d::config::to_json(base, true), base, out, problems) && !password_again::needed(base, out));
  CHECK(eh3d::config::load(R"({"machine":{"estop":{"release_ms":90},"password_again":"secret-password"}})", base, out, problems));
  CHECK(password_again::needed(base, out));
  CHECK(eh3d::config::to_json(out, true).find("secret-password") == std::string::npos);
}

// The limit is the one of the sign-in: the wrong passwords typed at either place add up.
void the_limit_of_the_sign_in() {
  auth::LoginThrottle address, person;
  const std::uint32_t source = 7, who = auth::user_key("admin");
  std::uint64_t now = 1000;
  for (int i = 0; i < 5; ++i) {
    CHECK(!password_again::before_try(address, person, false, source, who, now).blocked);
    password_again::after_try(address, person, source, who, now, false);
  }
  password_again::Wait wait = password_again::before_try(address, person, false, source, who, now);
  CHECK(wait.blocked && !wait.minute && wait.seconds == 30);
  CHECK(password_again::before_try(address, person, false, source + 1, who, now).blocked);   // the person is blocked from any other address too
  CHECK(!password_again::before_try(address, person, true, source + 1, who, now).blocked);   // except from a place they signed in from lately
  CHECK(password_again::before_try(address, person, true, source, who, now).blocked);
  now += 30000;
  CHECK(!password_again::before_try(address, person, false, source, who, now).blocked);
  password_again::after_try(address, person, source, who, now, true);   // a right password puts the counts back
  password_again::after_try(address, person, source, who, now, false);
  CHECK(!password_again::before_try(address, person, false, source, who, now).blocked);
}

void the_node_as_a_whole_per_minute() {
  auth::LoginThrottle address, person;
  for (std::uint32_t i = 0; i < auth::LoginThrottle::kMinuteFailures; ++i) password_again::after_try(address, person, 100 + i, 200 + i, 5000, false);
  const password_again::Wait wait = password_again::before_try(address, person, false, 999, 999, 5000);
  CHECK(wait.minute && !wait.blocked && wait.seconds == 60);
  CHECK(!password_again::before_try(address, person, false, 999, 999, 65000).minute);
}
}  // namespace

int main() {
  what_asks_for_the_password();
  the_limit_of_the_sign_in();
  the_node_as_a_whole_per_minute();
  if (failures != 0) return 1;
  std::printf("password_again: OK\n");
  return 0;
}
