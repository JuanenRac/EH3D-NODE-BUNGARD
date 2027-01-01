// =============================================================================
// EH3D-NODE-BUNGARD - tests/core_tests.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-BUNGARD host tests: the frames, the queue and the session rules, on a computer with a stand-in for the UART.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "../core/byte_queue.hpp"
#include "../core/drain.hpp"
#include "../core/estop_input.hpp"
#include "../core/token_brake.hpp"
#include "../core/frame.hpp"
#include "../core/node_config.hpp"
#include "../core/node_wiring.hpp"
#include "../core/send_loop.hpp"
#include "../core/session.hpp"

using namespace eh3d::bungard;

static int g_checks = 0;
static int g_failed = 0;
#define CHECK(cond)                                                       \
  do {                                                                    \
    ++g_checks;                                                           \
    if (!(cond)) { ++g_failed; std::printf("FAILED %s:%d  %s\n", __FILE__, __LINE__, #cond); } \
  } while (0)

static std::vector<std::uint8_t> make(Type t, const std::vector<std::uint8_t>& payload = {}) {
  std::vector<std::uint8_t> out(kMaxFrameBytes);
  const std::size_t n = encode(t, payload.data(), payload.size(), out.data(), out.size());
  out.resize(n);
  return out;
}

static Frame frame_of(Type t, const std::vector<std::uint8_t>& payload = {}) {
  Frame f;
  f.type = t;
  f.length = static_cast<std::uint16_t>(payload.size());
  for (std::size_t i = 0; i < payload.size(); ++i) f.payload[i] = payload[i];
  return f;
}

static std::vector<Frame> decode_all(Decoder& d, const std::vector<std::uint8_t>& bytes) {
  std::vector<Frame> out;
  Frame f;
  for (auto b : bytes) {
    if (d.feed(b, f)) {
      out.push_back(f);
      while (d.poll(f)) out.push_back(f);
    }
  }
  return out;
}

// ---- frames ----

static void frame_tests() {
  // known CRC-16/CCITT-FALSE value of "123456789"
  const std::uint8_t check[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
  CHECK(crc16(check, 9) == 0x29B1);

  const auto bytes = make(Type::Write, {0x43, 0x00, 0x43, 0xFF});
  CHECK(bytes.size() == kHeaderBytes + 4 + 2);
  CHECK(bytes[0] == kSync && bytes[1] == 0x05 && bytes[2] == 4 && bytes[3] == 0);

  Decoder d;
  Frame f;
  bool got = false;
  for (auto b : bytes) got = d.feed(b, f);
  CHECK(got && f.type == Type::Write && f.length == 4 && f.payload[0] == 0x43 && f.payload[3] == 0xFF);

  // empty payload
  Decoder d2;
  const auto ping = make(Type::Ping);
  bool g2 = false;
  for (auto b : ping) g2 = d2.feed(b, f);
  CHECK(g2 && f.type == Type::Ping && f.length == 0);

  // garbage before a frame, a false start of frame, and two frames back to back: both frames are found
  Decoder d3;
  std::vector<std::uint8_t> stream = {0x00, 0x13, 0xB5, 0xFF};  // 0xB5 starts a bogus frame (type 0xFF)
  const auto a = make(Type::Arm);
  const auto b2 = make(Type::Abort);
  stream.insert(stream.end(), a.begin(), a.end());
  stream.insert(stream.end(), b2.begin(), b2.end());
  // the false start claims a length from the next bytes (0xB5, 0x02 -> 693) so it only fails after that many bytes
  stream.insert(stream.end(), 800, 0x00);
  const auto last = make(Type::Ping);
  stream.insert(stream.end(), last.begin(), last.end());
  const auto seen = decode_all(d3, stream);
  CHECK(seen.size() == 3);
  if (seen.size() == 3) CHECK(seen[0].type == Type::Arm && seen[1].type == Type::Abort && seen[2].type == Type::Ping);
  CHECK(d3.damaged() >= 1);

  // a damaged byte drops the frame and is counted
  Decoder d4;
  auto bad = make(Type::Write, {1, 2, 3});
  bad[5] ^= 0x01;
  bool got4 = false;
  for (auto b : bad) got4 = d4.feed(b, f) || got4;
  CHECK(!got4 && d4.damaged() == 1);

  // a length above the maximum is rejected at once
  Decoder d5;
  const std::uint8_t huge[] = {kSync, 0x05, 0xFF, 0xFF};
  bool got5 = false;
  for (auto b : huge) got5 = d5.feed(b, f) || got5;
  CHECK(!got5 && d5.damaged() == 1);

  // largest payload round trip
  std::vector<std::uint8_t> big(kMaxPayload);
  for (std::size_t i = 0; i < big.size(); ++i) big[i] = static_cast<std::uint8_t>(i * 7);
  const auto bb = make(Type::Write, big);
  CHECK(bb.size() == kMaxFrameBytes);
  Decoder d6;
  bool got6 = false;
  for (auto b : bb) got6 = d6.feed(b, f);
  CHECK(got6 && f.length == kMaxPayload && f.payload[kMaxPayload - 1] == big.back());

  // too long to encode
  std::vector<std::uint8_t> out(kMaxFrameBytes + 8);
  CHECK(encode(Type::Write, big.data(), kMaxPayload + 1, out.data(), out.size()) == 0);
  CHECK(encode(Type::Write, big.data(), 10, out.data(), 5) == 0);
}

// ---- queue ----

static void queue_tests() {
  ByteQueue q(8);
  const std::uint8_t a[] = {1, 2, 3, 4, 5};
  CHECK(q.push(a, 5) && q.size() == 5 && q.free() == 3);
  CHECK(!q.push(a, 5) && q.size() == 5);  // all or nothing
  std::uint8_t out[8];
  CHECK(q.pop(out, 3) == 3 && out[0] == 1 && out[2] == 3);
  CHECK(q.push(a, 5) && q.size() == 7);  // wraps around
  CHECK(q.pop(out, 8) == 7 && out[0] == 4 && out[1] == 5 && out[2] == 1 && out[6] == 5);
  CHECK(q.size() == 0);
  CHECK(q.push(a, 5));
  q.clear();
  CHECK(q.size() == 0 && q.free() == 8);
}

// ---- session ----

struct FakeHardware : Hardware {
  ByteQueue queue{64};
  int flushes = 0, drivers_off = 0;
  std::vector<bool> dtr;
  std::vector<std::pair<Type, std::vector<std::uint8_t>>> replies;
  std::size_t queue_free() override { return queue.free(); }
  bool enqueue(const std::uint8_t* d, std::size_t n) override { return queue.push(d, n); }
  void flush_queue() override { ++flushes; queue.clear(); }
  void send_drivers_off() override { ++drivers_off; }
  void release_unit_spindle() override {}
  void set_dtr(bool on) override { dtr.push_back(on); }
  std::vector<std::pair<std::uint32_t, bool>> spindle;
  void set_spindle(std::uint32_t rpm, bool reverse) override { spindle.push_back({rpm, reverse}); }
  std::vector<std::pair<std::uint32_t, bool>> events;   // spindle commands queued among the bytes
  bool events_full = false;
  bool spindle_event(std::uint32_t rpm, bool reverse) override {
    if (events_full) return false;
    events.push_back({rpm, reverse});
    return true;
  }
  bool can_drain = true;   // there is something left to finish
  int drains = 0, drain_aborts = 0;
  bool begin_drain() override { if (!can_drain) return false; ++drains; return true; }
  void abort_drain() override { ++drain_aborts; }
  void reply(Type t, const std::uint8_t* p, std::size_t n) override { replies.push_back({t, std::vector<std::uint8_t>(p, p + n)}); }
  Error last_error() const {
    for (auto it = replies.rbegin(); it != replies.rend(); ++it)
      if (it->first == Type::Error) return static_cast<Error>(it->second[0]);
    return static_cast<Error>(0);
  }
};

static std::vector<std::uint8_t> text(const std::string& s) { return std::vector<std::uint8_t>(s.begin(), s.end()); }

static void session_tests() {
  Info info;
  info.major = 0; info.minor = 0; info.patch = 1; info.baud = 38400; info.queue_capacity = 64;

  {  // nothing works before Hello
    FakeHardware hw;
    Session s({"secret", false, 3000}, info, hw);
    s.on_frame(frame_of(Type::Arm), 0);
    CHECK(hw.last_error() == Error::NotAuthenticated && !s.armed());
    s.on_frame(frame_of(Type::Write, {0x43}), 0);
    CHECK(hw.queue.size() == 0);
  }
  {  // wrong token, right token
    FakeHardware hw;
    Session s({"secret", false, 3000}, info, hw);
    s.on_frame(frame_of(Type::Hello, text("secreT")), 0);
    CHECK(hw.last_error() == Error::BadToken && !s.authenticated());
    s.on_frame(frame_of(Type::Hello, text("secre")), 0);
    CHECK(hw.last_error() == Error::BadToken && !s.authenticated());
    s.on_frame(frame_of(Type::Hello, text("secret!")), 0);
    CHECK(!s.authenticated());
    s.on_frame(frame_of(Type::Hello, text("secret")), 0);
    CHECK(s.authenticated());
    CHECK(hw.replies.back().first == Type::Info && hw.replies.back().second.size() == 11);
    CHECK(hw.replies.back().second[2] == 1);
    CHECK(hw.replies.back().second[3] == (38400 & 0xFF) && hw.replies.back().second[4] == ((38400 >> 8) & 0xFF));
  }
  {  // a silent client is cut after the time for the Hello, one that guesses after the wrong Hellos allowed
    FakeHardware hw;
    Settings st;
    st.token = "secret";
    Session silent(st, info, hw);
    silent.on_tick(0);
    silent.on_tick(st.hello_timeout_ms);
    CHECK(!silent.close_requested());
    silent.on_tick(st.hello_timeout_ms + 1);
    CHECK(silent.close_requested() && hw.last_error() == Error::NotAuthenticated);
    Session guessing(st, info, hw);
    for (std::uint32_t i = 0; i + 1 < st.max_bad_hellos; ++i) guessing.on_frame(frame_of(Type::Hello, text("wrong!")), i);
    CHECK(!guessing.close_requested());
    guessing.on_frame(frame_of(Type::Hello, text("wrong!")), 10);
    CHECK(guessing.close_requested() && !guessing.authenticated());
    {  // what arrived behind the last wrong Hello in the same read is not obeyed: not the right token, not an order
      const std::size_t replies = hw.replies.size();
      guessing.on_frame(frame_of(Type::Hello, text("secret")), 11);
      guessing.on_frame(frame_of(Type::Arm), 11);
      guessing.on_frame(frame_of(Type::Write, {0x43}), 11);
      CHECK(!guessing.authenticated() && !guessing.armed() && hw.queue.size() == 0 && hw.replies.size() == replies);
    }
    {  // the same after the time for the Hello has run out
      silent.on_frame(frame_of(Type::Hello, text("secret")), st.hello_timeout_ms + 2);
      CHECK(!silent.authenticated());
    }
    {  // a program that was let in and then sends wrong Hellos can still stop the machine, and nothing else
      FakeHardware own;
      Session in(st, info, own);
      in.on_frame(frame_of(Type::Hello, text("secret")), 0);
      in.on_frame(frame_of(Type::Arm), 0);
      for (std::uint32_t i = 0; i < st.max_bad_hellos; ++i) in.on_frame(frame_of(Type::Hello, text("wrong!")), 1);
      CHECK(in.close_requested() && in.armed());
      in.on_frame(frame_of(Type::Write, {0x43}), 2);
      CHECK(own.queue.size() == 0);
      in.on_frame(frame_of(Type::Abort), 2);
      CHECK(!in.armed() && own.drivers_off == 1);
    }
    Session greeted(st, info, hw);
    greeted.on_tick(0);
    greeted.on_frame(frame_of(Type::Hello, text("secret")), 100);
    greeted.on_tick(st.hello_timeout_ms * 10);
    CHECK(greeted.authenticated() && !greeted.close_requested());
    Settings off = st;
    off.hello_timeout_ms = 0;
    off.max_bad_hellos = 0;
    Session patient(off, info, hw);
    patient.on_tick(0);
    for (int i = 0; i < 50; ++i) patient.on_frame(frame_of(Type::Hello, text("wrong!")), 1);
    CHECK(!patient.close_requested());   // wrong Hellos are not counted when the limit is 0 ...
    patient.on_tick(5000);
    CHECK(!patient.close_requested());
    patient.on_tick(5001);
    CHECK(patient.close_requested() && hw.last_error() == Error::NotAuthenticated);   // ... but a client that never greets is cut at the default time, however the setting says 0
  }
  {  // a node with no token refuses control unless the build allows open control
    FakeHardware hw;
    Session closed({"", false, 3000}, info, hw);
    closed.on_frame(frame_of(Type::Hello, {}), 0);
    CHECK(!closed.authenticated() && hw.last_error() == Error::OpenRefused);
    Session open({"", true, 3000}, info, hw);
    open.on_frame(frame_of(Type::Hello, {}), 0);
    CHECK(open.authenticated());
  }
  {  // writes need the session armed and room in the queue
    FakeHardware hw;
    Session s({"t", false, 3000}, info, hw);
    s.on_frame(frame_of(Type::Hello, text("t")), 0);
    s.on_frame(frame_of(Type::Write, {0x43, 0x43}), 1);
    CHECK(hw.last_error() == Error::NotArmed && hw.queue.size() == 0);
    s.on_frame(frame_of(Type::Arm), 2);
    CHECK(s.armed());
    s.on_frame(frame_of(Type::Write, {0x43, 0x43}), 3);
    CHECK(hw.queue.size() == 2);
    s.on_frame(frame_of(Type::Write, std::vector<std::uint8_t>(63, 0)), 4);  // 2 + 63 > 64
    CHECK(hw.last_error() == Error::QueueFull && hw.queue.size() == 2);
    s.on_frame(frame_of(Type::Write, std::vector<std::uint8_t>(62, 0)), 5);  // fits exactly
    CHECK(hw.queue.size() == 64);
  }
  {  // disarm empties the queue; dtr is passed on; a short Dtr frame is refused
    FakeHardware hw;
    Session s({"t", false, 3000}, info, hw);
    s.on_frame(frame_of(Type::Hello, text("t")), 0);
    s.on_frame(frame_of(Type::Dtr, {1}), 1);
    s.on_frame(frame_of(Type::Dtr, {0}), 2);
    CHECK(hw.dtr.size() == 2 && hw.dtr[0] && !hw.dtr[1]);
    s.on_frame(frame_of(Type::Dtr, {}), 3);
    CHECK(hw.last_error() == Error::BadFrame);
    s.on_frame(frame_of(Type::Arm), 4);
    s.on_frame(frame_of(Type::Write, {1, 2, 3}), 5);
    s.on_frame(frame_of(Type::Disarm), 6);
    CHECK(!s.armed() && hw.queue.size() == 0 && hw.flushes == 1 && hw.drivers_off == 0);
  }
  {  // abort empties the queue, switches the drivers off and disarms
    FakeHardware hw;
    Session s({"t", false, 3000}, info, hw);
    s.on_frame(frame_of(Type::Hello, text("t")), 0);
    s.on_frame(frame_of(Type::Arm), 1);
    s.on_frame(frame_of(Type::Write, {1, 2, 3}), 2);
    s.on_frame(frame_of(Type::Abort), 3);
    CHECK(!s.armed() && hw.queue.size() == 0 && hw.drivers_off == 1);
  }
  {  // an armed session that goes quiet is stopped; a ping keeps it alive
    FakeHardware hw;
    Session s({"t", false, 1000}, info, hw);
    s.on_frame(frame_of(Type::Hello, text("t")), 0);
    s.on_frame(frame_of(Type::Arm), 100);
    s.on_frame(frame_of(Type::Write, {1, 2, 3}), 200);
    s.on_tick(1100);
    CHECK(s.armed() && hw.drivers_off == 0);
    s.on_frame(frame_of(Type::Ping), 1150);
    s.on_tick(2100);
    CHECK(s.armed() && hw.drivers_off == 0);
    s.on_tick(2200);
    CHECK(!s.armed() && hw.drivers_off == 1 && hw.queue.size() == 0 && hw.last_error() == Error::IdleTimeout);
    s.on_tick(9999);  // already stopped: no second stop
    CHECK(hw.drivers_off == 1);
  }
  {  // an idle session that is not armed is left alone
    FakeHardware hw;
    Session s({"t", false, 1000}, info, hw);
    s.on_frame(frame_of(Type::Hello, text("t")), 0);
    s.on_tick(100000);
    CHECK(hw.drivers_off == 0 && s.authenticated());
  }
  {  // a dropped connection while armed stops the machine and forgets the login
    FakeHardware hw;
    Session s({"t", false, 3000}, info, hw);
    s.on_frame(frame_of(Type::Hello, text("t")), 0);
    s.on_frame(frame_of(Type::Arm), 1);
    s.on_frame(frame_of(Type::Write, {1, 2, 3}), 2);
    s.on_disconnect();
    CHECK(!s.armed() && !s.authenticated() && hw.drivers_off == 1 && hw.queue.size() == 0);
    s.on_frame(frame_of(Type::Arm), 3);
    CHECK(!s.armed());  // must log in again
  }
  {  // the clock wraps without stopping a live session
    FakeHardware hw;
    Session s({"t", false, 1000}, info, hw);
    s.on_frame(frame_of(Type::Hello, text("t")), 0xFFFFFF00u);
    s.on_frame(frame_of(Type::Arm), 0xFFFFFF10u);
    s.on_tick(0x00000100u);  // 0x1F0 ms later, across the wrap
    CHECK(s.armed());
    s.on_tick(0x00000500u);  // more than 1000 ms
    CHECK(!s.armed());
  }
  {  // unknown frame types from the program are refused
    FakeHardware hw;
    Session s({"t", false, 3000}, info, hw);
    s.on_frame(frame_of(Type::Hello, text("t")), 0);
    s.on_frame(frame_of(Type::Status), 1);
    CHECK(hw.last_error() == Error::BadFrame);
  }
}


static void spindle_tests() {
  Info info;
  info.queue_capacity = 64;
  auto rpm = [](unsigned v, int dir = -1) {
    std::vector<std::uint8_t> p = {static_cast<std::uint8_t>(v & 0xFF), static_cast<std::uint8_t>(v >> 8)};
    if (dir >= 0) p.push_back(static_cast<std::uint8_t>(dir));
    return p;
  };
  {  // the spindle starts only while armed; stopping is always allowed
    FakeHardware hw;
    Session s({"t", false, 3000}, info, hw);
    s.on_frame(frame_of(Type::Hello, text("t")), 0);
    s.on_frame(frame_of(Type::Spindle, rpm(12000)), 1);
    CHECK(hw.last_error() == Error::NotArmed && hw.spindle.empty());
    s.on_frame(frame_of(Type::Spindle, rpm(0)), 2);
    CHECK(hw.spindle.empty());
    s.on_frame(frame_of(Type::Arm), 3);
    s.on_frame(frame_of(Type::Spindle, rpm(12000)), 4);
    CHECK(hw.spindle.size() == 1 && hw.spindle[0].first == 12000 && !hw.spindle[0].second && s.spindle_rpm() == 12000);
    s.on_frame(frame_of(Type::Spindle, rpm(0)), 5);
    CHECK(hw.spindle.size() == 2 && hw.spindle[1].first == 0 && s.spindle_rpm() == 0);
  }
  {  // never above the configured maximum; a short frame is refused
    FakeHardware hw;
    Session s({"t", false, 3000}, info, hw);
    s.on_frame(frame_of(Type::Hello, text("t")), 0);
    s.on_frame(frame_of(Type::Arm), 1);
    s.on_frame(frame_of(Type::Spindle, rpm(60000)), 2);
    CHECK(hw.spindle.back().first == 24000);
    s.on_frame(frame_of(Type::Spindle, {1}), 3);
    CHECK(hw.last_error() == Error::BadFrame);
  }
  {  // a node built without a spindle says so
    FakeHardware hw;
    Settings st{"t", false, 3000};
    st.max_rpm = 0;
    Session s(st, info, hw);
    s.on_frame(frame_of(Type::Hello, text("t")), 0);
    s.on_frame(frame_of(Type::Arm), 1);
    s.on_frame(frame_of(Type::Spindle, rpm(1000)), 2);
    CHECK(hw.last_error() == Error::NoSpindle && hw.spindle.empty());
  }
  {  // the direction cannot change while turning, nor right after stopping
    FakeHardware hw;
    Session s({"t", false, 60000}, info, hw);
    s.on_frame(frame_of(Type::Hello, text("t")), 0);
    s.on_frame(frame_of(Type::Arm), 1);
    s.on_frame(frame_of(Type::Spindle, rpm(8000, 0)), 2);
    s.on_frame(frame_of(Type::Spindle, rpm(8000, 1)), 3);
    CHECK(hw.last_error() == Error::SpindleDirection && !s.spindle_reverse() && s.spindle_rpm() == 8000);
    s.on_frame(frame_of(Type::Spindle, rpm(9000)), 4);  // the same direction: just a new speed
    CHECK(s.spindle_rpm() == 9000);
    s.on_frame(frame_of(Type::Spindle, rpm(0)), 1000);
    s.on_frame(frame_of(Type::Spindle, rpm(8000, 1)), 2000);  // only 1000 ms after the stop
    CHECK(hw.last_error() == Error::SpindleSettling && s.spindle_rpm() == 0);
    s.on_frame(frame_of(Type::Spindle, rpm(8000, 1)), 4500);  // 3500 ms
    CHECK(s.spindle_rpm() == 8000 && s.spindle_reverse() && hw.spindle.back().second);
  }
  {  // abort, disarm, a quiet session and a dropped link all stop the spindle
    for (int how = 0; how < 4; ++how) {
      FakeHardware hw;
      Session s({"t", false, 1000}, info, hw);
      s.on_frame(frame_of(Type::Hello, text("t")), 0);
      s.on_frame(frame_of(Type::Arm), 1);
      s.on_frame(frame_of(Type::Spindle, rpm(20000)), 2);
      if (how == 0) s.on_frame(frame_of(Type::Abort), 3);
      if (how == 1) s.on_frame(frame_of(Type::Disarm), 3);
      if (how == 2) s.on_tick(2000);
      if (how == 3) s.on_disconnect();
      CHECK(s.spindle_rpm() == 0 && hw.spindle.back().first == 0);
    }
  }
}

static void home_tests() {
  Info info;
  info.queue_capacity = 64;
  {  // StopOnHome drops the rest of the queue when a watched lamp lights, once
    FakeHardware hw;
    Session s({"t", false, 3000}, info, hw);
    s.on_frame(frame_of(Type::Hello, text("t")), 0);
    s.on_frame(frame_of(Type::Arm), 1);
    s.on_frame(frame_of(Type::Write, {1, 2, 3, 4}), 2);
    s.on_frame(frame_of(Type::StopOnHome, {2}), 3);  // Y
    CHECK(s.stop_on_home() == 2);
    s.on_inputs(0x01);  // HOME X lights: not watched
    s.on_inputs(0x08);  // ENABLE: not an axis
    CHECK(hw.queue.size() == 4 && hw.flushes == 0);
    s.on_inputs(0x03);  // HOME X and HOME Y
    CHECK(hw.queue.size() == 0 && hw.flushes == 1 && s.stop_on_home() == 0);
    CHECK(hw.replies.back().first == Type::HomeSeen && hw.replies.back().second[0] == 0x03);
    s.on_inputs(0x03);  // asked for once: no second flush
    CHECK(hw.flushes == 1);
  }
  {  // a stop, a disarm and a short frame
    FakeHardware hw;
    Session s({"t", false, 3000}, info, hw);
    s.on_frame(frame_of(Type::Hello, text("t")), 0);
    s.on_frame(frame_of(Type::StopOnHome, {7}), 1);
    s.on_frame(frame_of(Type::Disarm), 2);
    CHECK(s.stop_on_home() == 0);
    s.on_frame(frame_of(Type::StopOnHome, {}), 3);
    CHECK(hw.last_error() == Error::BadFrame);
    s.on_frame(frame_of(Type::StopOnHome, {0xFF}), 4);
    CHECK(s.stop_on_home() == 7);  // only the three axes
    s.on_frame(frame_of(Type::Abort), 5);
    CHECK(s.stop_on_home() == 0);
  }
}

static void drain_tests() {
  Info info;
  info.queue_capacity = 64;
  Settings finish{"t", false, 3000};
  finish.finish_on_loss = true;
  {  // by default a lost program stops everything, as before
    FakeHardware hw;
    Session s({"t", false, 3000}, info, hw);
    s.on_frame(frame_of(Type::Hello, text("t")), 0);
    s.on_frame(frame_of(Type::Arm), 1);
    s.on_frame(frame_of(Type::Write, {1, 2, 3}), 2);
    s.on_disconnect();
    CHECK(hw.drains == 0 && hw.drivers_off == 1 && hw.queue.size() == 0 && !s.draining());
  }
  {  // with finish_on_loss the queue is kept and the node starts to finish it
    FakeHardware hw;
    Session s(finish, info, hw);
    s.on_frame(frame_of(Type::Hello, text("t")), 0);
    s.on_frame(frame_of(Type::Arm), 1);
    s.on_frame(frame_of(Type::Spindle, {0x10, 0x27, 0, 1}), 2);   // 10000 rpm, forward, at the end of the queue
    s.on_frame(frame_of(Type::Write, {1, 2, 3}), 3);
    s.on_disconnect();
    CHECK(hw.drains == 1 && hw.drivers_off == 0 && hw.queue.size() == 3 && s.draining() && !s.armed());
    CHECK(hw.events.size() == 1 && hw.events[0].first == 10000 && hw.spindle.empty());
  }
  {  // nothing left to finish: the machine stops as usual
    FakeHardware hw;
    hw.can_drain = false;
    Session s(finish, info, hw);
    s.on_frame(frame_of(Type::Hello, text("t")), 0);
    s.on_frame(frame_of(Type::Arm), 1);
    s.on_disconnect();
    CHECK(hw.drivers_off == 1 && !s.draining());
  }
  {  // a program that goes quiet while connected also leaves the node finishing
    FakeHardware hw;
    Settings quick = finish;
    quick.idle_ms = 1000;
    Session s(quick, info, hw);
    s.on_frame(frame_of(Type::Hello, text("t")), 0);
    s.on_frame(frame_of(Type::Arm), 100);
    s.on_frame(frame_of(Type::Write, {1, 2, 3}), 200);
    s.on_tick(2000);
    CHECK(s.draining() && hw.queue.size() == 3 && hw.last_error() == Error::IdleTimeout && hw.drivers_off == 0);
  }
  {  // a new connection to a node that is finishing: nothing new is taken, Ping is welcome, Abort ends it
    FakeHardware hw;
    Settings again = finish;
    again.draining = true;
    Session s(again, info, hw);
    s.on_frame(frame_of(Type::Hello, text("t")), 0);
    CHECK(s.authenticated() && s.draining());
    s.on_frame(frame_of(Type::Arm), 1);
    CHECK(hw.last_error() == Error::Draining && !s.armed());
    s.on_frame(frame_of(Type::Write, {1}), 2);
    CHECK(hw.last_error() == Error::Draining && hw.queue.size() == 0);
    s.on_frame(frame_of(Type::Spindle, {0x10, 0x27}), 3);
    CHECK(hw.last_error() == Error::Draining && hw.spindle.empty());
    s.on_frame(frame_of(Type::Ping), 4);
    CHECK(hw.drivers_off == 0);
    s.on_frame(frame_of(Type::Abort), 5);
    CHECK(hw.drain_aborts == 1 && hw.drivers_off == 1 && !s.draining());
  }
  {  // the state machine: it ends when the queue is empty, when the time is up or on an abort
    struct Fake : DrainHardware {
      bool is_busy = true;
      int stops = 0;
      bool busy() override { return is_busy; }
      void stop_all() override { ++stops; is_busy = false; }
    };
    Fake fake;
    Drain d;
    d.configure(1000);
    CHECK(d.begin(0, fake) && d.active());
    d.tick(500, fake);
    CHECK(d.active() && fake.stops == 0);
    fake.is_busy = false;
    d.tick(600, fake);
    CHECK(!d.active() && fake.stops == 1);
    Fake other;
    Drain late;
    late.configure(1000);
    CHECK(late.begin(0, other));
    late.tick(1000, other);
    CHECK(!late.active() && other.stops == 1);   // gives up after the time allowed
    Fake idle;
    idle.is_busy = false;
    Drain none;
    CHECK(!none.begin(0, idle) && !none.active());   // nothing to finish
    Fake third;
    Drain stopped;
    stopped.configure(60000);
    CHECK(stopped.begin(0, third));
    stopped.abort(third);
    CHECK(!stopped.active() && third.stops == 1);
    stopped.abort(third);
    CHECK(third.stops == 1);   // already ended
  }
}

// The spindle across the immediate and the queued commands, and across connections.
static void spindle_safety_tests() {
  struct HistoryHardware : FakeHardware {
    bool turned = false, was_reverse = false;
    std::uint32_t stopped_at = 0;
    void drop_spindle_events() { events.clear(); }
    bool spindle_stopped_since(bool& reverse, std::uint32_t& at) {
      if (!turned) return false;
      reverse = was_reverse;
      at = stopped_at;
      return true;
    }
  };
  Info info;
  info.queue_capacity = 4096;
  auto now_cmd = [](unsigned rpm, int dir) { return std::vector<std::uint8_t>{static_cast<std::uint8_t>(rpm & 0xFF), static_cast<std::uint8_t>(rpm >> 8), static_cast<std::uint8_t>(dir)}; };
  auto later_cmd = [](unsigned rpm, int dir) { return std::vector<std::uint8_t>{static_cast<std::uint8_t>(rpm & 0xFF), static_cast<std::uint8_t>(rpm >> 8), static_cast<std::uint8_t>(dir), 1}; };
  auto armed = [&](Session& s) {
    s.on_frame(frame_of(Type::Hello, text("t")), 1000);
    s.on_frame(frame_of(Type::Arm), 1001);
  };
  {  // a stop ordered now is not followed by a start that was still waiting in the queue
    HistoryHardware hw;
    Session s({"t", false, 60000}, info, hw);
    armed(s);
    s.on_frame(frame_of(Type::Spindle, later_cmd(8000, 0)), 1002);
    s.on_frame(frame_of(Type::Spindle, now_cmd(0, 0)), 1003);
    CHECK(hw.events.empty() && !hw.spindle.empty() && hw.spindle.back().first == 0);
  }
  {  // a spindle started the other way through the queue is not turned round by an immediate command
    HistoryHardware hw;
    Session s({"t", false, 60000}, info, hw);
    armed(s);
    s.on_frame(frame_of(Type::Spindle, later_cmd(8000, 1)), 1002);
    s.on_frame(frame_of(Type::Spindle, now_cmd(8000, 0)), 1003);
    CHECK(hw.last_error() == Error::SpindleDirection && hw.spindle.empty());
  }
  {  // a stop ordered now, then a queued start the other way: the settling time still counts
    HistoryHardware hw;
    Session s({"t", false, 60000}, info, hw);
    armed(s);
    s.on_frame(frame_of(Type::Spindle, now_cmd(8000, 0)), 1002);
    s.on_frame(frame_of(Type::Spindle, now_cmd(0, 0)), 1003);
    s.on_frame(frame_of(Type::Spindle, later_cmd(8000, 1)), 1004);
    CHECK(hw.last_error() == Error::SpindleSettling && hw.events.empty());
    s.on_frame(frame_of(Type::Spindle, later_cmd(8000, 1)), 4500);
    CHECK(hw.events.size() == 1);
  }
  {  // a new connection does not forget which way the spindle was just turning
    HistoryHardware hw;
    hw.turned = true;
    hw.stopped_at = 900;
    Session s({"t", false, 60000}, info, hw);
    armed(s);
    s.on_frame(frame_of(Type::Spindle, now_cmd(8000, 1)), 1002);
    CHECK(hw.last_error() == Error::SpindleSettling && hw.spindle.empty());
    s.on_frame(frame_of(Type::Spindle, later_cmd(8000, 1)), 1003);
    CHECK(hw.events.empty());
    s.on_frame(frame_of(Type::Spindle, now_cmd(8000, 1)), 4000);
    CHECK(hw.spindle.size() == 1 && hw.spindle.back().second);
  }
  {  // the same direction needs no wait, and a stamp a little ahead of the session's clock counts as just now
    HistoryHardware hw;
    hw.turned = true;
    hw.was_reverse = true;
    hw.stopped_at = 1010;
    Session s({"t", false, 60000}, info, hw);
    armed(s);
    s.on_frame(frame_of(Type::Spindle, now_cmd(8000, 0)), 1002);
    CHECK(hw.last_error() == Error::SpindleSettling && hw.spindle.empty());
    hw.was_reverse = false;
    s.on_frame(frame_of(Type::Spindle, now_cmd(8000, 0)), 1003);
    CHECK(hw.spindle.size() == 1);
  }
}

static void queued_spindle_tests() {
  Info info;
  info.queue_capacity = 4096;
  auto cmd = [](unsigned rpm, int dir) {
    return std::vector<std::uint8_t>{static_cast<std::uint8_t>(rpm & 0xFF), static_cast<std::uint8_t>(rpm >> 8), static_cast<std::uint8_t>(dir < 0 ? 0 : dir), 1};
  };
  {  // it needs the machine armed, and waits in the queue instead of acting at once
    FakeHardware hw;
    Session s({"t", false, 3000}, info, hw);
    s.on_frame(frame_of(Type::Hello, text("t")), 0);
    s.on_frame(frame_of(Type::Spindle, cmd(12000, 0)), 1);
    CHECK(hw.last_error() == Error::NotArmed && hw.events.empty());
    s.on_frame(frame_of(Type::Arm), 2);
    s.on_frame(frame_of(Type::Spindle, cmd(12000, 0)), 3);
    CHECK(hw.events.size() == 1 && hw.events[0].first == 12000 && !hw.events[0].second && hw.spindle.empty() && s.spindle_rpm() == 0);
    s.on_frame(frame_of(Type::Spindle, cmd(0, 0)), 4);
    CHECK(hw.events.size() == 2 && hw.events[1].first == 0);
    s.on_frame(frame_of(Type::Spindle, cmd(60000, 0)), 5);   // above the top speed: cut to it
    CHECK(hw.events.back().first == 24000);
  }
  {  // the direction cannot change while the queued spindle turns, nor before the pause between a stop and a start has lasted long enough
    FakeHardware hw;
    hw.queue = ByteQueue(4096);
    Settings st{"t", false, 60000};
    st.reverse_delay_ms = 100;   // 100 ms = 384 bytes of the stream
    Session s(st, info, hw);
    s.on_frame(frame_of(Type::Hello, text("t")), 0);
    s.on_frame(frame_of(Type::Arm), 1);
    s.on_frame(frame_of(Type::Spindle, cmd(8000, 0)), 2);
    s.on_frame(frame_of(Type::Spindle, cmd(8000, 1)), 3);
    CHECK(hw.last_error() == Error::SpindleDirection && hw.events.size() == 1);
    s.on_frame(frame_of(Type::Write, std::vector<std::uint8_t>(500, 0)), 4);
    s.on_frame(frame_of(Type::Spindle, cmd(0, 0)), 5);
    s.on_frame(frame_of(Type::Write, std::vector<std::uint8_t>(300, 0)), 6);   // 300 bytes of pause: too short
    s.on_frame(frame_of(Type::Spindle, cmd(8000, 1)), 7);
    CHECK(hw.last_error() == Error::SpindleSettling && hw.events.size() == 2);
    s.on_frame(frame_of(Type::Write, std::vector<std::uint8_t>(100, 0)), 8);   // 400 bytes: enough
    s.on_frame(frame_of(Type::Spindle, cmd(8000, 1)), 9);
    CHECK(hw.events.size() == 3 && hw.events[2].second);
  }
  {  // a spindle started through the queue is stopped by Abort and Disarm, and cannot be turned the other way while it runs
    FakeHardware hw;
    hw.queue = ByteQueue(4096);
    Session s({"t", false, 24000}, info, hw);
    s.on_frame(frame_of(Type::Hello, text("t")), 0);
    s.on_frame(frame_of(Type::Arm), 1);
    s.on_frame(frame_of(Type::Spindle, cmd(24000, 0)), 2);
    s.on_frame(frame_of(Type::Spindle, std::vector<std::uint8_t>{0x00, 0x30, 1, 0}), 3);   // 12288 rpm, reverse, at once
    CHECK(hw.last_error() == Error::SpindleDirection && hw.spindle.empty());
    s.on_frame(frame_of(Type::Abort), 4);
    CHECK(hw.spindle.size() == 1 && hw.spindle[0].first == 0);
    s.on_frame(frame_of(Type::Hello, text("t")), 5);
    s.on_frame(frame_of(Type::Arm), 6);
    s.on_frame(frame_of(Type::Spindle, cmd(24000, 0)), 7);
    s.on_frame(frame_of(Type::Disarm), 8);
    CHECK(hw.spindle.size() == 2 && hw.spindle[1].first == 0);
  }
  {  // a queue that cannot take another command says so
    FakeHardware hw;
    hw.events_full = true;
    Session s({"t", false, 3000}, info, hw);
    s.on_frame(frame_of(Type::Hello, text("t")), 0);
    s.on_frame(frame_of(Type::Arm), 1);
    s.on_frame(frame_of(Type::Spindle, cmd(8000, 0)), 2);
    CHECK(hw.last_error() == Error::QueueFull);
  }
}

static void send_loop_tests() {
  // a connection that takes everything: all the bytes go, in as many tries as it needs
  std::vector<std::uint8_t> data(100, 7), got;
  std::uint32_t clock = 0;
  auto now = [&]() { return clock; };
  auto pause = [&]() { clock += 10; };
  auto takes_30 = [&](const std::uint8_t* p, std::size_t n) { SendTry r; r.sent = n < 30 ? static_cast<long>(n) : 30; got.insert(got.end(), p, p + r.sent); return r; };
  CHECK(send_within(data.data(), data.size(), 1000, takes_30, now, pause) && got.size() == 100);
  // a connection with no room that never frees: it gives up at the limit instead of waiting for ever
  clock = 0;
  int tries = 0;
  auto never = [&](const std::uint8_t*, std::size_t) { ++tries; SendTry r; r.again = true; return r; };
  CHECK(!send_within(data.data(), data.size(), 1000, never, now, pause));
  CHECK(clock >= 1000 && clock <= 1010 && tries > 50 && tries < 200);
  // room that comes back in time
  clock = 0;
  int calls = 0;
  got.clear();
  auto late = [&](const std::uint8_t* p, std::size_t n) { SendTry r; if (++calls < 5) { r.again = true; return r; } r.sent = static_cast<long>(n); got.insert(got.end(), p, p + n); return r; };
  CHECK(send_within(data.data(), data.size(), 1000, late, now, pause) && got.size() == 100);
  // a failed connection is not waited for; a clock that wraps does not end the wait early
  auto broken = [&](const std::uint8_t*, std::size_t) { return SendTry{}; };
  CHECK(!send_within(data.data(), data.size(), 1000, broken, now, pause));
  clock = 0xFFFFFF00u;
  tries = 0;
  CHECK(!send_within(data.data(), data.size(), 1000, never, now, pause) && static_cast<std::uint32_t>(clock - 0xFFFFFF00u) >= 1000);
  // nothing to send is sent
  CHECK(send_within(data.data(), 0, 1000, never, now, pause));
}

// ---- the safety invariants, with a model of the spindle that turns only when the hardware is told to ----

// The hardware as the machine is: the queue sends bytes a few at a time, a spindle command in the queue is applied when the bytes before it are sent, a flush throws away what
// has not gone out (and the commands with it), and the spindle turns at the last speed it was given. What the session believes is not consulted: only this is.
struct PhysicalHardware : Hardware {
  std::vector<std::uint8_t> bytes;
  std::uint64_t written = 0, sent = 0;
  struct Event { std::uint64_t at; std::uint32_t rpm; bool reverse; };
  std::vector<Event> events;
  std::uint32_t rpm = 0;
  bool drivers_on = false;
  int drains = 0;
  std::size_t queue_free() override { return 64 - bytes.size(); }
  bool enqueue(const std::uint8_t* d, std::size_t n) override {
    if (n > queue_free()) return false;
    bytes.insert(bytes.end(), d, d + n);
    written += n;
    drivers_on = true;
    return true;
  }
  void flush_queue() override { bytes.clear(); events.clear(); written = sent; }
  void send_drivers_off() override { drivers_on = false; }
  void release_unit_spindle() override {}
  void set_dtr(bool) override {}
  void set_spindle(std::uint32_t r, bool) override { rpm = r; }
  bool spindle_event(std::uint32_t r, bool reverse) override {
    if (events.size() >= 8) return false;
    events.push_back({written, r, reverse});
    return true;
  }
  bool begin_drain() override { return false; }
  void abort_drain() override {}
  void reply(Type, const std::uint8_t*, std::size_t) override {}
  // The writer sends `n` bytes and applies the commands that were queued before them.
  void send(std::size_t n) {
    for (std::size_t i = 0; i < n && !bytes.empty(); ++i) { bytes.erase(bytes.begin()); ++sent; }
    std::vector<Event> left;
    for (const Event& e : events) {
      if (e.at <= sent) rpm = e.rpm; else left.push_back(e);
    }
    events = left;
  }
};

static void safety_invariants() {
  Info info;
  info.queue_capacity = 64;
  std::uint32_t seed = 12345;
  auto next = [&seed](std::uint32_t n) { seed = seed * 1664525u + 1013904223u; return (seed >> 8) % n; };
  auto rpm_payload = [](unsigned v, int dir, bool queued) {
    std::vector<std::uint8_t> p = {static_cast<std::uint8_t>(v & 0xFF), static_cast<std::uint8_t>(v >> 8), static_cast<std::uint8_t>(dir < 0 ? 0 : dir), static_cast<std::uint8_t>(queued ? 1 : 0)};
    return p;
  };
  int stops_checked = 0;
  for (int run = 0; run < 40; ++run) {
    PhysicalHardware hw;
    Session s({"t", false, 3000}, info, hw);
    s.on_frame(frame_of(Type::Hello, text("t")), 0);
    std::uint32_t now = 0;
    for (int step = 0; step < 400; ++step) {
      now += 10 + next(40);
      bool stopped = false;
      switch (next(14)) {
        case 0: s.on_frame(frame_of(Type::Arm), now); break;
        case 1: case 2: s.on_frame(frame_of(Type::Write, std::vector<std::uint8_t>(1 + next(6), 0x43)), now); break;
        case 3: s.on_frame(frame_of(Type::Spindle, rpm_payload(1000 + next(20000), static_cast<int>(next(2)), false)), now); break;
        case 4: case 5: s.on_frame(frame_of(Type::Spindle, rpm_payload(1000 + next(20000), static_cast<int>(next(2)), true)), now); break;
        case 6: s.on_frame(frame_of(Type::Spindle, rpm_payload(0, 0, next(2) == 0)), now); break;
        case 7: case 8: hw.send(1 + next(8)); break;
        case 9: s.on_frame(frame_of(Type::Abort), now); stopped = true; break;
        case 10: s.on_frame(frame_of(Type::Disarm), now); stopped = true; break;
        case 11: s.on_frame(frame_of(Type::StopOnHome, {7}), now); s.on_inputs(7); stopped = true; break;
        case 12: s.on_tick(now + 4000); stopped = s.armed() == false; break;   // a quiet link: stopped when it was armed
        default: s.emergency_stop(); stopped = true; break;
      }
      if (stopped) {
        ++stops_checked;
        // after any way of stopping, the spindle is not turning and nothing waiting in the queue can start it
        CHECK(hw.rpm == 0);
        CHECK(hw.events.empty());
        CHECK(hw.bytes.empty());
        // and nothing that the writer sends afterwards starts it
        hw.send(64);
        CHECK(hw.rpm == 0);
        now += 100;
      }
    }
  }
  CHECK(stops_checked > 1000);
  // the stop reaches the hardware even when the session believes the spindle is already stopped (its copy of the state cannot be trusted)
  FakeHardware fh;
  Session s({"t", false, 3000}, info, fh);
  s.on_frame(frame_of(Type::Hello, text("t")), 0);
  s.on_frame(frame_of(Type::Arm), 1);
  s.on_frame(frame_of(Type::Abort), 2);
  CHECK(!fh.spindle.empty() && fh.spindle.back().first == 0);
  const std::size_t after_abort = fh.spindle.size();
  s.on_frame(frame_of(Type::Disarm), 3);
  CHECK(fh.spindle.size() == after_abort + 1 && fh.spindle.back().first == 0);
}

// The link fails in the middle of work (the cable is cut, the program dies, the Wi-Fi drops): whatever the machine was doing, it stops, and the next connection works.
// A fixed seed, so the run is the same every time.
static void link_cut_tests() {
  Info info;
  info.queue_capacity = 64;
  std::uint32_t seed = 777;
  auto next = [&seed](std::uint32_t n) { seed = seed * 1664525u + 1013904223u; return (seed >> 8) % n; };
  for (int run = 0; run < 25; ++run) {
    PhysicalHardware hw;
    Session s({"t", false, 3000}, info, hw);
    std::uint32_t now = 0;
    bool stopped = true;
    bool back = true;
    bool writes = true;
    for (int cut = 0; cut < 6; ++cut) {
      s.on_frame(frame_of(Type::Hello, text("t")), now);
      s.on_frame(frame_of(Type::Arm), now);
      for (int i = 0; i < 12; ++i) {
        now += 10 + next(40);
        if (next(3) == 0) s.on_frame(frame_of(Type::Spindle, {0x10, 0x27}), now);
        else s.on_frame(frame_of(Type::Write, std::vector<std::uint8_t>(1 + next(6), 0x43)), now);
        hw.send(next(4));
      }
      s.on_disconnect();
      stopped = stopped && hw.rpm == 0 && hw.events.empty() && hw.bytes.empty() && !hw.drivers_on && !s.armed() && !s.authenticated();
      // the program comes back: it signs in, arms and its bytes are accepted again
      now += 50;
      s.on_frame(frame_of(Type::Hello, text("t")), now);
      s.on_frame(frame_of(Type::Arm), now);
      s.on_frame(frame_of(Type::Write, {0x43, 0x43, 0x43}), now);
      back = back && s.authenticated() && s.armed();
      writes = writes && hw.bytes.size() == 3;
    }
    CHECK(stopped);
    CHECK(back);
    CHECK(writes);
  }
}

// The line to the control unit as the writer of the firmware drives it: the bytes of the queue go out in order and a stop writes its own bytes after
// them. It keeps every byte that reached the line.
struct LineHardware : FakeHardware, StopLine {
  bool drops = false;       // the build option that empties the FIFO at a stop
  SpindleLatch latch;
  std::vector<std::uint8_t> line;
  std::size_t gone = 0;     // how many bytes of `line` have left the chip; the rest wait in its FIFO
  explicit LineHardware(bool drop = false) : drops(drop), latch(drop ? kTxFifoBytes : 0) {}
  void drop_unsent() override { line.resize(gone); }
  void write(std::uint8_t byte) override { line.push_back(byte); }
  void send(std::size_t n) {
    std::uint8_t buf[64];
    const std::size_t got = queue.pop(buf, n < sizeof buf ? n : sizeof buf);
    latch.sent(buf, got);
    line.insert(line.end(), buf, buf + got);
  }
  void send_drivers_off() override {
    FakeHardware::send_drivers_off();
    queue.clear();
    eh3d::bungard::drivers_off(*this, latch, drops);   // FakeHardware has a counter of the same name
  }
  void release_unit_spindle() override { release_spindle(*this, latch); }
};

// The first latch of the control unit after the bytes that reached it.
static std::uint8_t unit_latch(const std::vector<std::uint8_t>& line) {
  std::uint8_t latch = 0x80;
  for (const std::uint8_t b : line)
    if ((b & 0xC0) == 0x80) latch = b;
  return latch;
}

// A stop that empties the FIFO: whatever part of it had left the chip, the unit ends with the drivers off and its spindle released.
static void stop_with_fifo_tests() {
  using Bytes = std::vector<std::uint8_t>;
  Info info;
  info.queue_capacity = 64;
  // start with the chuck held, a step, the program's own release, another step
  const Bytes stream{0xE8, 0xB0, 0xB5, 0x03, 0xA0, 0x03};
  for (std::size_t gone = 0; gone <= stream.size(); ++gone) {
    LineHardware hw(true);
    Session s({"t", false, 3000}, info, hw);
    s.on_frame(frame_of(Type::Hello, text("t")), 0);
    s.on_frame(frame_of(Type::Arm), 1);
    s.on_frame(frame_of(Type::Write, stream), 2);
    hw.send(64);
    hw.gone = gone;
    s.on_frame(frame_of(Type::Abort), 3);
    Bytes want(stream.begin(), stream.begin() + static_cast<std::ptrdiff_t>(gone));
    want.push_back(0xC0);
    want.push_back(0xA0);   // the release goes even when the program's own was in the FIFO, and the chuck stays held
    CHECK(hw.line == want);
    CHECK((unit_latch(hw.line) & 0x10) == 0);
    // a second stop may drop the first one before it left: it says all of it again
    s.emergency_stop();
    CHECK((unit_latch(hw.line) & 0x10) == 0);
    CHECK(hw.line == want);
  }
  {  // a run byte the program released longer ago than the FIFO holds: only the drivers-off byte
    SpindleLatch latch(kTxFifoBytes);
    const Bytes run{0x90, 0x80};
    latch.sent(run.data(), run.size());
    const Bytes steps(kTxFifoBytes, 0x03);
    latch.sent(steps.data(), steps.size() - 1);
    std::uint8_t byte = 0;
    SpindleLatch still = latch;
    CHECK(still.release(byte) && byte == 0x80);
    latch.sent(steps.data(), 1);
    CHECK(!latch.release(byte));
  }
  {  // the stop a node sends when it starts: it knows nothing of the unit, so the drivers-off byte alone
    LineHardware hw;
    drivers_off(hw, hw.latch, false);
    CHECK((hw.line == Bytes{0xC0}));
  }
}

// The settings of a stop: off unless the build or the panel says so, and a setting never takes away what the build turned on.
static void stop_setting_tests() {
  using eh3d::config::StopSetting;
  for (const bool set : {false, true})
    for (const bool built : {false, true}) {
      const StopSetting e = eh3d::config::effective_stop({set, !set}, {built, false});
      CHECK(e.drop_tx_fifo == (set || built));
      CHECK(e.safe_state_on_restart == !set);
    }
  const StopSetting none = eh3d::config::effective_stop(StopSetting{}, {false, false});
  CHECK(!none.drop_tx_fifo && !none.safe_state_on_restart);
  // on the line: the factory setting leaves the FIFO as before, the setting of the panel empties it
  Info info;
  info.queue_capacity = 64;
  const std::vector<std::uint8_t> stream{0x03, 0x03, 0x03};
  for (const bool drop : {false, true}) {
    LineHardware hw(eh3d::config::effective_stop({drop, false}, {false, false}).drop_tx_fifo);
    Session s({"t", false, 3000}, info, hw);
    s.on_frame(frame_of(Type::Hello, text("t")), 0);
    s.on_frame(frame_of(Type::Arm), 1);
    s.on_frame(frame_of(Type::Write, stream), 2);
    hw.send(64);
    hw.gone = 1;
    s.on_frame(frame_of(Type::Abort), 3);
    std::vector<std::uint8_t> want = drop ? std::vector<std::uint8_t>{0x03} : stream;
    want.push_back(0xC0);
    CHECK(hw.line == want);
  }
}

static void unit_spindle_tests() {
  using Bytes = std::vector<std::uint8_t>;
  Info info;
  info.queue_capacity = 64;
  // the start of the control unit's spindle (enables, run bit, speed level 5) and one step byte
  const Bytes start{0xE8, 0x90, 0x95, 0x03};
  auto armed = [&](LineHardware& hw, Session& s, const Bytes& bytes) {
    s.on_frame(frame_of(Type::Hello, text("t")), 0);
    s.on_frame(frame_of(Type::Arm), 1);
    s.on_frame(frame_of(Type::Write, bytes), 2);
    CHECK(hw.line.empty());
  };
  for (int how = 0; how < 4; ++how) {  // Abort, a quiet link, a dropped connection, the panel's stop: the same two bytes
    LineHardware hw;
    Session s({"t", false, 3000}, info, hw);
    armed(hw, s, start);
    hw.send(64);
    if (how == 0) s.on_frame(frame_of(Type::Abort), 3);
    if (how == 1) s.on_tick(9000);
    if (how == 2) s.on_disconnect();
    if (how == 3) s.emergency_stop();
    CHECK((hw.line == Bytes{0xE8, 0x90, 0x95, 0x03, 0xC0, 0x80}));
    // a second stop has nothing left to release
    s.emergency_stop();
    CHECK((hw.line == Bytes{0xE8, 0x90, 0x95, 0x03, 0xC0, 0x80, 0xC0}));
  }
  {  // Disarm flushes what had not gone out and releases the spindle, with no drivers-off byte of its own
    LineHardware hw;
    Session s({"t", false, 3000}, info, hw);
    armed(hw, s, Bytes{0xE8, 0x90, 0x95, 0x80});
    hw.send(3);  // the byte that would have released it is still in the queue
    s.on_frame(frame_of(Type::Disarm), 3);
    CHECK((hw.line == Bytes{0xE8, 0x90, 0x95, 0x80}));
    CHECK(hw.queue.size() == 0);
  }
  {  // the auxiliary output (it holds the chuck) stays as it was
    LineHardware hw;
    Session s({"t", false, 3000}, info, hw);
    armed(hw, s, Bytes{0xB7});
    hw.send(64);
    s.on_frame(frame_of(Type::Abort), 3);
    CHECK((hw.line == Bytes{0xB7, 0xC0, 0xA0}));
  }
  {  // a run byte that never left the queue, a spindle the program released and a stream with no latch byte: only the drivers-off byte
    const Bytes streams[] = {Bytes{0xE8, 0x90}, Bytes{0x90, 0x80}, Bytes{0x03, 0x43, 0xD0}};
    const std::size_t sent[] = {1, 2, 3};
    const Bytes want[] = {Bytes{0xE8, 0xC0}, Bytes{0x90, 0x80, 0xC0}, Bytes{0x03, 0x43, 0xD0, 0xC0}};
    for (int i = 0; i < 3; ++i) {
      LineHardware hw;
      Session s({"t", false, 3000}, info, hw);
      armed(hw, s, streams[i]);
      hw.send(sent[i]);
      s.on_frame(frame_of(Type::Abort), 3);
      CHECK(hw.line == want[i]);
    }
  }
}

// ---- the proof of the token and the sealed frames ----

static std::string hex(const std::uint8_t* d, std::size_t n) {
  static const char* digits = "0123456789abcdef";
  std::string out;
  for (std::size_t i = 0; i < n; ++i) { out += digits[d[i] >> 4]; out += digits[d[i] & 15]; }
  return out;
}

static Frame sealed_of(const link_auth::Key& key, std::uint32_t counter, Type t, const std::vector<std::uint8_t>& payload = {}) {
  std::vector<std::uint8_t> out(payload.size() + link_auth::kSealOverhead);
  link_auth::seal(key, counter, static_cast<std::uint8_t>(t), payload.data(), payload.size(), out.data());
  return frame_of(Type::Sealed, out);
}

static void link_auth_tests() {
  Info info;
  info.queue_capacity = 64;
  link_auth::Nonce nonce{};
  for (std::size_t i = 0; i < nonce.size(); ++i) nonce[i] = static_cast<std::uint8_t>(i);
  // known answers, computed with another implementation (Python's hmac): the program and the node must agree byte for byte
  const eh3d::hash::Digest mac = link_auth::hello_mac("secret", nonce);
  CHECK(hex(mac.data(), mac.size()) == "509220c4ea072981d0028076109905d22a096eb1c3602868de5bbfc2b4d41b0c");
  const link_auth::Key key = link_auth::session_key("secret", nonce);
  const std::uint8_t head[5] = {1, 0, 0, 0, static_cast<std::uint8_t>(Type::Arm)};
  const auto tag = link_auth::tag(key, head, sizeof head);
  CHECK(hex(tag.data(), tag.size()) == "5a4ac94510cca3165a189ea55a41c7cc");
  // the token never travels: the greeting holds only the HMAC
  const std::vector<std::uint8_t> greeting(mac.begin(), mac.end());
  CHECK(std::string(greeting.begin(), greeting.end()).find("secret") == std::string::npos);

  Settings st{"secret", false, 3000};
  st.allow_plain_token = false;   // what the node's own setting gives by default
  {  // the node sends the challenge, refuses the token in the clear and takes the proof
    FakeHardware hw;
    Session s(st, info, hw);
    s.challenge(nonce);
    CHECK(hw.replies.back().first == Type::Challenge && hw.replies.back().second == std::vector<std::uint8_t>(nonce.begin(), nonce.end()));
    s.on_frame(frame_of(Type::Hello, text("secret")), 0);
    CHECK(hw.last_error() == Error::PlainRefused && !s.authenticated());
    std::vector<std::uint8_t> wrong = greeting;
    wrong[0] ^= 1;
    s.on_frame(frame_of(Type::HelloMac, wrong), 0);
    CHECK(hw.last_error() == Error::BadToken && !s.authenticated());
    s.on_frame(frame_of(Type::HelloMac, greeting), 0);
    CHECK(s.authenticated() && s.sealed() && hw.replies.back().first == Type::Info);
    // in the clear nothing is taken any more
    s.on_frame(frame_of(Type::Arm), 1);
    CHECK(hw.last_error() == Error::NotSealed && !s.armed());
    // sealed, in order, it is
    s.on_frame(sealed_of(key, 1, Type::Arm), 2);
    CHECK(s.armed());
    s.on_frame(sealed_of(key, 2, Type::Write, {0x43, 0x00}), 3);
    CHECK(hw.queue.size() == 2);
    // the same frame again (an old counter) is refused and the connection closed; nothing behind it is obeyed
    s.on_frame(sealed_of(key, 2, Type::Write, {0x43}), 4);
    CHECK(hw.last_error() == Error::BadSeal && s.close_requested() && hw.queue.size() == 2);
    s.on_frame(sealed_of(key, 3, Type::Write, {0x43}), 5);
    CHECK(hw.queue.size() == 2);
  }
  {  // a changed tag, a skipped counter, a frame too short and a greeting inside a sealed frame
    for (int kind = 0; kind < 4; ++kind) {
      FakeHardware hw;
      Session s(st, info, hw);
      s.challenge(nonce);
      s.on_frame(frame_of(Type::HelloMac, greeting), 0);
      Frame f = sealed_of(key, 1, Type::Arm);
      if (kind == 0) f.payload[f.length - 1] ^= 0x80;
      if (kind == 1) f = sealed_of(key, 2, Type::Arm);
      if (kind == 2) f = frame_of(Type::Sealed, {1, 0, 0});
      if (kind == 3) f = sealed_of(key, 1, Type::HelloMac, greeting);
      s.on_frame(f, 1);
      CHECK(!s.armed());
      CHECK(hw.last_error() == (kind == 3 ? Error::BadFrame : Error::BadSeal));
    }
  }
  {  // a proof without a challenge, a sealed frame before the proof, and the wrong proofs count like wrong Hellos
    FakeHardware hw;
    Session s(st, info, hw);
    s.on_frame(frame_of(Type::HelloMac, greeting), 0);
    CHECK(hw.last_error() == Error::NotAuthenticated && !s.authenticated());
    s.challenge(nonce);
    s.on_frame(sealed_of(key, 1, Type::Arm), 0);
    CHECK(hw.last_error() == Error::NotAuthenticated && !s.armed());
    std::vector<std::uint8_t> wrong = greeting;
    wrong[5] ^= 1;
    for (std::uint32_t i = 0; i < st.max_bad_hellos; ++i) s.on_frame(frame_of(Type::HelloMac, wrong), i);
    CHECK(s.close_requested());
  }
  {  // with the setting on, a program that only knows the token in the clear is still let in (and its session is not sealed)
    Settings plain = st;
    plain.allow_plain_token = true;
    FakeHardware hw;
    Session s(plain, info, hw);
    s.challenge(nonce);
    s.on_frame(frame_of(Type::Hello, text("secret")), 0);
    CHECK(s.authenticated() && !s.sealed());
    s.on_frame(frame_of(Type::Arm), 1);
    CHECK(s.armed());
  }
  {  // a link cut forgets the seal: the next connection proves the token again
    FakeHardware hw;
    Session s(st, info, hw);
    s.challenge(nonce);
    s.on_frame(frame_of(Type::HelloMac, greeting), 0);
    s.on_disconnect();
    CHECK(!s.authenticated() && !s.sealed());
  }
}

// ---- the emergency-stop input, the brake on wrong tokens, the update and the restart ----

struct BootHardware : FakeHardware {
  SpindleMemory memory;
  bool spindle_coasting_until(std::uint32_t now_ms, std::uint32_t& until_ms) override { return memory.coasting_until(now_ms, until_ms); }
};

static void estop_input_tests() {
  {  // off by default: a pin that nobody wired never holds the node stopped
    EstopInput in;
    CHECK(!in.enabled() && !in.update(false, 0) && !in.update(true, 1) && !in.pressed());
  }
  EstopSettings on;
  on.enabled = true;
  CHECK(!on.active_low);   // from the factory: a normally closed contact to ground
  // The simulated wiring: the pin has its pull-up, so it reads low only while the contact closes the loop to ground.
  {  // NC: starts on the safe side, and is released only after the released level (low, closed loop) has lasted
    EstopInput in(on);
    CHECK(in.pressed());
    CHECK(in.update(false, 100));              // released level seen: not enough yet
    CHECK(in.update(false, 100 + on.release_ms - 1));
    CHECK(!in.update(false, 100 + on.release_ms));
    CHECK(!in.pressed());
  }
  {  // NC: a press is taken at the first reading, and a bounce restarts the wait
    EstopInput in(on);
    in.update(false, 0);
    CHECK(!in.update(false, 1000));
    CHECK(in.update(true, 1001));              // the contact opened
    CHECK(in.update(false, 1002));
    CHECK(in.update(true, 1030));              // bounce
    CHECK(in.update(false, 1031));
    CHECK(in.update(false, 1031 + on.release_ms - 1));
    CHECK(!in.update(false, 1031 + on.release_ms));
  }
  {  // NC: a cut wire stops a running machine, and a node that starts with the wire cut never releases
    EstopInput running(on);
    running.update(false, 0);
    CHECK(!running.update(false, 1000));
    CHECK(running.update(true, 1001));         // cut: the pull-up reads high
    CHECK(running.update(true, 100000));
    EstopInput boot(on);
    CHECK(boot.update(true, 0) && boot.update(true, 100000));
  }
  EstopSettings no = on;
  no.active_low = true;
  {  // NO, chosen in the settings: the open pin is the released one and the closed contact is the press
    EstopInput in(no);
    CHECK(in.pressed());
    in.update(true, 0);
    CHECK(!in.update(true, 1000));
    CHECK(in.update(false, 1001));
    CHECK(in.update(true, 1002));
    CHECK(!in.update(true, 1002 + no.release_ms));
  }
  {  // NO: a cut wire reads as released, which is why it is not the factory setting
    EstopInput in(no);
    in.update(true, 0);
    CHECK(!in.update(true, 1000));
  }
  Info info;
  info.queue_capacity = 64;
  Settings st;
  st.token = "secret";
  {  // the press stops everything at once, tells the program, and nothing starts while it lasts
    FakeHardware hw;
    Session s(st, info, hw);
    s.on_frame(frame_of(Type::Hello, text("secret")), 0);
    s.on_frame(frame_of(Type::Arm), 1);
    s.on_frame(frame_of(Type::Write, {0x43, 0x00}), 2);
    s.on_frame(frame_of(Type::Spindle, {0xE8, 0x03}), 3);
    CHECK(s.armed() && hw.queue.size() == 2 && s.spindle_rpm() == 1000);
    const int off = hw.drivers_off;
    s.on_estop(true);
    CHECK(!s.armed() && hw.queue.size() == 0 && hw.drivers_off == off + 1 && s.spindle_rpm() == 0 && hw.spindle.back().first == 0);
    CHECK(hw.last_error() == Error::EmergencyStop && s.estop_active());
    s.on_frame(frame_of(Type::Arm), 4);
    CHECK(!s.armed() && hw.last_error() == Error::EmergencyStop);
    s.on_frame(frame_of(Type::Write, {0x43}), 5);
    CHECK(hw.queue.size() == 0);
    s.on_frame(frame_of(Type::Spindle, {0xE8, 0x03}), 6);
    CHECK(s.spindle_rpm() == 0 && hw.spindle.back().first == 0);
    s.on_frame(frame_of(Type::Spindle, {0xE8, 0x03, 0x00, 0x01}), 6);   // at the end of the queue
    CHECK(hw.events.empty());
    s.on_frame(frame_of(Type::Spindle, {0x00, 0x00}), 7);               // stopping is always welcome
    CHECK(hw.last_error() == Error::EmergencyStop && s.spindle_rpm() == 0);
    s.on_estop(true);                                                   // the same level again is not a new press
    CHECK(hw.drivers_off == off + 1);
    s.on_estop(false);
    CHECK(!s.estop_active() && !s.armed());                             // letting go does not arm the machine
    s.on_frame(frame_of(Type::Write, {0x43}), 8);
    CHECK(hw.last_error() == Error::NotArmed && hw.queue.size() == 0);
    s.on_frame(frame_of(Type::Arm), 9);
    CHECK(s.armed());
  }
  {  // a node with nobody connected still stops, and a program that connects while the button is down cannot arm
    FakeHardware hw;
    Session s(st, info, hw);
    s.on_estop(true);
    CHECK(hw.drivers_off == 1 && hw.last_error() == static_cast<Error>(0));
    s.on_frame(frame_of(Type::Hello, text("secret")), 0);
    s.on_frame(frame_of(Type::Arm), 1);
    CHECK(!s.armed() && hw.last_error() == Error::EmergencyStop);
  }
  {  // a finishing job is ended by the press
    FakeHardware hw;
    Settings fin = st;
    fin.finish_on_loss = true;
    Session s(fin, info, hw);
    s.on_frame(frame_of(Type::Hello, text("secret")), 0);
    s.on_frame(frame_of(Type::Arm), 1);
    s.on_disconnect();
    CHECK(s.draining());
    s.on_estop(true);
    CHECK(!s.draining() && hw.drain_aborts >= 1 && hw.drivers_off >= 1);
  }
}

// The task of the link can be held up (a send to a program that does not read) for longer than a button is pressed: the press is remembered until it has been carried out.
static void short_press_tests() {
  Info info;
  info.queue_capacity = 64;
  Settings st;
  st.token = "secret";
  FakeHardware hw;
  Session s(st, info, hw);
  s.on_frame(frame_of(Type::Hello, text("secret")), 0);
  s.on_frame(frame_of(Type::Arm), 1);
  StopInput stop;
  apply_stop(stop, s);
  CHECK(s.armed());
  stop.set(true);
  stop.set(true);
  stop.set(false);  // pressed and let go between two turns of the link
  CHECK(stop.pending());
  apply_stop(stop, s);
  CHECK(!s.armed() && !s.estop_active() && !stop.pending() && hw.last_error() == Error::EmergencyStop);
  s.on_frame(frame_of(Type::Write, {0x43, 0x00, 0x01, 0x02}), 2);
  CHECK(hw.queue.size() == 0 && hw.last_error() == Error::NotArmed);
  s.on_frame(frame_of(Type::Arm), 3);
  apply_stop(stop, s);  // the press is carried out once: it does not stop the machine again
  CHECK(s.armed());
  const int off = hw.drivers_off;
  stop.set(true);  // a button that stays down
  apply_stop(stop, s);
  apply_stop(stop, s);
  CHECK(s.estop_active() && !s.armed() && hw.drivers_off == off + 1);
}

static void token_brake_tests() {
  Info info;
  info.queue_capacity = 64;
  TokenBrake brake(3, 1000, 4000);
  Settings st;
  st.token = "secret";
  st.max_bad_hellos = 2;
  st.brake = &brake;
  FakeHardware hw;
  {  // two wrong tokens close the connection, and the count goes on in the next one
    Session a(st, info, hw);
    a.on_frame(frame_of(Type::Hello, text("wrong!")), 10);
    a.on_frame(frame_of(Type::Hello, text("wrong!")), 11);
    CHECK(a.close_requested() && brake.failures() == 2 && !brake.locked(12));
  }
  {  // the third wrong token over two connections locks the node: even the right one is refused
    Session b(st, info, hw);
    b.on_frame(frame_of(Type::Hello, text("wrong!")), 20);
    CHECK(hw.last_error() == Error::BadToken && brake.locked(21));
    Session c(st, info, hw);
    c.on_frame(frame_of(Type::Hello, text("secret")), 500);
    CHECK(!c.authenticated() && hw.last_error() == Error::Locked);
    c.on_frame(frame_of(Type::Hello, text("secret")), 1019);
    CHECK(!c.authenticated());
    Session d(st, info, hw);
    d.on_frame(frame_of(Type::Hello, text("secret")), 1020);
    CHECK(d.authenticated() && !brake.locked(1021) && brake.failures() == 0);
  }
  {  // every further failure doubles the wait, up to the ceiling; a right token puts it all back
    TokenBrake own(1, 1000, 3000);
    own.failed(0);
    CHECK(own.locked(999) && !own.locked(1000));
    own.failed(1000);
    CHECK(own.locked(2999) && !own.locked(3000));
    own.failed(3000);
    CHECK(own.locked(5999) && !own.locked(6000));
    own.failed(6000);
    CHECK(own.locked(8999) && !own.locked(9000));
    own.succeeded();
    CHECK(!own.locked(6001));
    own.failed(7000);
    CHECK(own.locked(7999) && !own.locked(8000));
    TokenBrake off(0);
    for (int i = 0; i < 100; ++i) off.failed(0);
    CHECK(!off.locked(0));
  }
  {  // the lock is read on a clock that wraps
    TokenBrake own(1, 1000, 1000);
    own.failed(0xFFFFFF00u);
    CHECK(own.locked(0xFFFFFF01u) && own.locked(0x10u) && !own.locked(0xFFFFFF00u + 1000));
  }
}

static void update_and_boot_tests() {
  Info info;
  info.queue_capacity = 64;
  Settings st;
  st.token = "secret";
  {  // no arming while an image is being installed, and an armed machine stops when it starts
    FakeHardware hw;
    Session s(st, info, hw);
    s.on_frame(frame_of(Type::Hello, text("secret")), 0);
    s.on_frame(frame_of(Type::Arm), 1);
    s.on_frame(frame_of(Type::Write, {0x43}), 2);
    s.on_update_busy(true);
    CHECK(!s.armed() && hw.queue.size() == 0 && hw.drivers_off == 1);
    s.on_frame(frame_of(Type::Arm), 3);
    CHECK(!s.armed() && hw.last_error() == Error::UpdateBusy);
    s.on_update_busy(true);
    CHECK(hw.drivers_off == 1);
    s.on_update_busy(false);
    s.on_frame(frame_of(Type::Arm), 4);
    CHECK(s.armed());
  }
  {  // the panel's stop button: what arrived behind it is not obeyed, and the program is told why
    FakeHardware hw;
    Session s(st, info, hw);
    s.on_frame(frame_of(Type::Hello, text("secret")), 0);
    s.on_frame(frame_of(Type::Arm), 1);
    std::atomic<bool> button{true};
    apply_panel_stop(button, s);
    CHECK(!button.load() && !s.armed() && hw.drivers_off == 1 && hw.last_error() == Error::PanelStop);
    s.on_frame(frame_of(Type::Write, {0x43}), 2);
    CHECK(hw.queue.size() == 0 && hw.last_error() == Error::NotArmed);
    apply_panel_stop(button, s);
    CHECK(hw.drivers_off == 1);
  }
  {  // a guesser on one computer does not lock out the program on another; many addresses together are slowed, never for more than ten seconds
    AddressBrakes brakes(3, 1000, 300000);
    for (int i = 0; i < 3; ++i) brakes.of(1, 0).failed(0);
    CHECK(brakes.of(1, 1).locked(1) && !brakes.of(2, 1).locked(1) && brakes.locked(1));
    for (int i = 0; i < 40; ++i) brakes.everybody().failed(0);
    CHECK(brakes.everybody().locked(9999) && !brakes.everybody().locked(10000));
    for (std::uint32_t address = 10; address < 30; ++address) brakes.of(address, 2);
    CHECK(brakes.of(1, 3).locked(3));   // a locked address keeps its slot while others are free to take
    Settings own = st;
    TokenBrake mine(3, 1000, 4000), all(1, 1000, 4000);
    all.failed(0);
    own.brake = &mine;
    own.global_brake = &all;
    FakeHardware hw;
    Session s(own, info, hw);
    s.on_frame(frame_of(Type::Hello, text("secret")), 5);
    CHECK(!s.authenticated() && hw.last_error() == Error::Locked);
  }
  {  // the rescue network opens after the node has been out of reach for the whole time, at the start or later
    RescueWatch watch(90);
    for (int i = 0; i < 20; ++i) CHECK(!watch.update(true, 10));
    for (int i = 0; i < 8; ++i) CHECK(!watch.update(false, 10));
    CHECK(watch.update(false, 10));
    CHECK(!watch.update(true, 10) && !watch.update(false, 10));
    CHECK(image_is_reachable(true, false, false) && image_is_reachable(false, true, false));
    CHECK(!image_is_reachable(false, true, true) && !image_is_reachable(false, false, false));
  }
  {  // the numbers of the codes are part of the link: the program that drives the node names the same ones
    const std::uint8_t numbers[] = {static_cast<std::uint8_t>(Error::EmergencyStop), static_cast<std::uint8_t>(Error::Locked), static_cast<std::uint8_t>(Error::UpdateBusy),
                                    static_cast<std::uint8_t>(Error::PanelStop)};
    CHECK(numbers[0] == 15 && numbers[1] == 16 && numbers[2] == 17 && numbers[3] == 18);
  }
  {  // after a restart no spindle starts until the wait has passed, in either direction, and then the usual rules apply
    BootHardware hw;
    hw.memory.booted(100, 3000);
    Session s(st, info, hw);
    s.on_frame(frame_of(Type::Hello, text("secret")), 100);
    s.on_frame(frame_of(Type::Arm), 101);
    s.on_frame(frame_of(Type::Spindle, {0xE8, 0x03, 0x00}), 200);
    CHECK(s.spindle_rpm() == 0 && hw.last_error() == Error::SpindleSettling);
    s.on_frame(frame_of(Type::Spindle, {0xE8, 0x03, 0x01}), 3099);
    CHECK(s.spindle_rpm() == 0 && hw.last_error() == Error::SpindleSettling);
    s.on_frame(frame_of(Type::Spindle, {0xE8, 0x03, 0x00, 0x01}), 3000);   // queued start: same wait
    CHECK(hw.events.empty());
    s.on_frame(frame_of(Type::Spindle, {0xE8, 0x03, 0x01}), 3100);
    CHECK(s.spindle_rpm() == 1000 && s.spindle_reverse());
    s.on_frame(frame_of(Type::Spindle, {0x00, 0x00}), 3101);               // stopping is never held back
    CHECK(s.spindle_rpm() == 0);
  }
  {  // a node that did not restart, or with the wait off, behaves as before
    BootHardware hw;
    hw.memory.booted(0, 0);
    Session s(st, info, hw);
    s.on_frame(frame_of(Type::Hello, text("secret")), 0);
    s.on_frame(frame_of(Type::Arm), 1);
    s.on_frame(frame_of(Type::Spindle, {0xE8, 0x03, 0x01}), 2);
    CHECK(s.spindle_rpm() == 1000);
  }
}

int main() {
  send_loop_tests();
  frame_tests();
  queue_tests();
  session_tests();
  spindle_tests();
  home_tests();
  drain_tests();
  queued_spindle_tests();
  spindle_safety_tests();
  safety_invariants();
  link_cut_tests();
  unit_spindle_tests();
  stop_with_fifo_tests();
  stop_setting_tests();
  link_auth_tests();
  estop_input_tests();
  short_press_tests();
  token_brake_tests();
  update_and_boot_tests();
  std::printf("%d checks, %d failed\n", g_checks, g_failed);
  return g_failed == 0 ? 0 : 1;
}
