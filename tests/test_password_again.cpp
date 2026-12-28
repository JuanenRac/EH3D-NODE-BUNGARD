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
  // what a stop and a restart send: either way asks, on and off
  s = base; s.machine.stop.drop_tx_fifo = true; CHECK(password_again::needed(base, s) && password_again::needed(s, base));
  s = base; s.machine.stop.safe_state_on_restart = true; CHECK(password_again::needed(base, s) && password_again::needed(s, base));
  s = base; s.machine.update.allow_unsigned_upload = true;
  CHECK(password_again::needed(base, s));
  CHECK(!password_again::needed(s, s));
  CHECK(!password_again::needed(s, base));   // switching it off asks nothing
  s = base; s.machine.update.server_enabled = true; CHECK(password_again::needed(base, s));   // switching on the update from the server asks
  s = base; s.machine.update.server_key = std::string(64, 'a'); CHECK(password_again::needed(base, s));
  {
    Settings on = base; on.machine.update.server_enabled = true;
    CHECK(!password_again::needed(on, base));   // switching it off only makes the node safer
  }
  s = base; s.node_name = "other"; s.machine.link.queue_bytes += 1024; s.machine.link.hello_timeout_ms += 1; s.machine.vfd.poll_ms += 1;
  s.machine.selfcheck.enabled = !s.machine.selfcheck.enabled;
  CHECK(!password_again::needed(base, s));   // every other setting is saved as before

  // through the document the panel sends: the same values resent ask nothing, a changed one does, and the password in the document is not a setting
  Settings out;
  eh3d::config::Problems problems;
  CHECK(eh3d::config::load(eh3d::config::to_json(base, true), base, out, problems) && !password_again::needed(base, out));
  CHECK(eh3d::config::load(R"({"machine":{"estop":{"release_ms":90},"password_again":"secret-password"}})", base, out, problems));
  CHECK(password_again::needed(base, out));
  CHECK(eh3d::config::to_json(out, true).find("secret-password") == std::string::npos);
}

// Whatever can undo a protection asks too: the master switch and the wiring of the pins, the spindle and its drive, and what stops the machine when the program is gone.
void what_could_undo_a_protection() {
  Settings base = eh3d::config::default_settings("aabbcc");
  Settings s = base;
#define ASKS(change) do { s = base; change; if (!password_again::needed(base, s)) { std::printf("FAIL %s:%d does not ask: %s\n", __FILE__, __LINE__, #change); ++failures; } } while (0)
  ASKS(s.machine.pinout.enabled = !s.machine.pinout.enabled);
  ASKS(s.machine.uart.tx += 1); ASKS(s.machine.uart.rx += 1); ASKS(s.machine.uart.dtr += 1); ASKS(s.machine.uart.dcd += 1); ASKS(s.machine.uart.ri += 1);
  ASKS(s.machine.uart.cts += 1); ASKS(s.machine.uart.dsr += 1); ASKS(s.machine.uart.rs232_inverted = !s.machine.uart.rs232_inverted);
  ASKS(s.machine.lamps.home_x += 1); ASKS(s.machine.lamps.home_y += 1); ASKS(s.machine.lamps.home_z += 1); ASKS(s.machine.lamps.enable += 1); ASKS(s.machine.lamps.tool += 1);
  ASKS(s.machine.lamps.active_low = !s.machine.lamps.active_low);
  ASKS(s.machine.spindle.max_rpm += 1); ASKS(s.machine.spindle.pwm_pin += 1); ASKS(s.machine.spindle.pwm_hz += 1); ASKS(s.machine.spindle.fwd_pin += 1); ASKS(s.machine.spindle.rev_pin += 1);
  ASKS(s.machine.spindle.pwm_inverted = !s.machine.spindle.pwm_inverted); ASKS(s.machine.spindle.dir_single = !s.machine.spindle.dir_single);
  ASKS(s.machine.spindle.outputs_active_low = !s.machine.spindle.outputs_active_low); ASKS(s.machine.spindle.reverse_delay_ms += 1); ASKS(s.machine.spindle.boot_settle_ms += 1);
  ASKS(s.machine.spindle.drive = eh3d::config::SpindleDrive::kModbus);
  ASKS(s.machine.rs485.tx += 1); ASKS(s.machine.rs485.rx += 1); ASKS(s.machine.rs485.de += 1); ASKS(s.machine.rs485.baud += 1);
  ASKS(s.machine.vfd.slave += 1); ASKS(s.machine.vfd.max_hz += 1); ASKS(s.machine.vfd.reply_timeout_ms += 1); ASKS(s.machine.vfd.tries += 1);
  ASKS(s.machine.vfd.frames_confirmed = !s.machine.vfd.frames_confirmed); ASKS(s.machine.vfd.fn_control += 1); ASKS(s.machine.vfd.fn_read += 1); ASKS(s.machine.vfd.fn_frequency += 1);
  ASKS(s.machine.vfd.run_forward += 1); ASKS(s.machine.vfd.run_reverse += 1); ASKS(s.machine.vfd.stop += 1); ASKS(s.machine.vfd.read_frequency += 1);
  ASKS(s.machine.link.idle_ms += 1); ASKS(s.machine.link.max_drain_s += 1); ASKS(s.machine.link.max_bad_hellos += 1);
  ASKS(s.machine.link.brake_free_tries = 0); ASKS(s.machine.link.brake_first_wait_ms += 1); ASKS(s.machine.link.brake_max_wait_ms += 1);
  ASKS(s.machine.link.allow_open = true); ASKS(s.machine.link.allow_plain_token = true); ASKS(s.machine.link.finish_on_loss = true);
#undef ASKS
  base.machine.link.allow_open = base.machine.link.allow_plain_token = base.machine.link.finish_on_loss = true;
  s = base; s.machine.link.allow_open = s.machine.link.allow_plain_token = s.machine.link.finish_on_loss = false;
  CHECK(!password_again::needed(base, s));   // switching them off only makes the node safer

}

// Creating a user, changing a password and making somebody an administrator ask too: without that, an open session makes itself a password that answers every other question.
void what_of_the_users_asks() {
  CHECK(password_again::needed_for_user("", "a-new-password"));
  CHECK(password_again::needed_for_user("admin", ""));
  CHECK(password_again::needed_for_user("viewer", "a-new-password"));
  CHECK(!password_again::needed_for_user("viewer", ""));   // taking a right away
  CHECK(!password_again::needed_for_user("", ""));
}

// The network settings ask: every member of the way in, the address, the Wi-Fi, the access point, the names and who may use the panel.
void what_of_the_network_asks() {
  Settings base = eh3d::config::default_settings("aabbcc");
  base.sta.enabled = true; base.sta.ssid = "home"; base.sta.password = "home-password";
  base.sta.backup.push_back({"spare", "spare-password"});
  Settings s = base;
#define ASKS(change) do { s = base; change; if (!password_again::needed(base, s)) { std::printf("FAIL %s:%d does not ask: %s\n", __FILE__, __LINE__, #change); ++failures; } } while (0)
  ASKS(s.node_id = "other-id"); ASKS(s.hostname = "other"); ASKS(s.uplink = s.uplink == eh3d::config::Uplink::kWifi ? eh3d::config::Uplink::kEthernet : eh3d::config::Uplink::kWifi);
  ASKS(s.web = eh3d::config::WebMode::kHttp); ASKS(s.admin_sources = "192.168.1.0/24");
  ASKS(s.ip.dhcp = !s.ip.dhcp); ASKS(s.ip.address = "192.168.1.9"); ASKS(s.ip.netmask = "255.255.0.0"); ASKS(s.ip.gateway = "192.168.1.1"); ASKS(s.ip.dns1 = "1.1.1.1"); ASKS(s.ip.dns2 = "9.9.9.9");
  ASKS(s.ap.enabled = !s.ap.enabled); ASKS(s.ap.ssid = "x"); ASKS(s.ap.security = eh3d::config::WifiSecurity::kOpen); ASKS(s.ap.password = "another-password"); ASKS(s.ap.channel = 3);
  ASKS(s.ap.hidden = !s.ap.hidden); ASKS(s.ap.max_clients -= 1); ASKS(s.ap.tx_power_dbm -= 1); ASKS(s.ap.bandwidth_mhz = 40); ASKS(s.ap.country = "FR");
  ASKS(s.sta.enabled = false); ASKS(s.sta.ssid = "cafe"); ASKS(s.sta.password = "another-password"); ASKS(s.sta.backup.clear()); ASKS(s.sta.backup[0].ssid = "x");
  ASKS(s.sta.backup[0].password = "another-password");
  ASKS(s.machine.link.token = "another-token"); ASKS(s.machine.link.port += 1);
#undef ASKS
  s = base; s.node_name = "other"; s.language = "es"; s.time.zone = "UTC1"; s.auto_restart_hours = 24;
  CHECK(!password_again::needed(base, s));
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
  what_could_undo_a_protection();
  what_of_the_users_asks();
  what_of_the_network_asks();
  the_limit_of_the_sign_in();
  the_node_as_a_whole_per_minute();
  if (failures != 0) return 1;
  std::printf("password_again: OK\n");
  return 0;
}
