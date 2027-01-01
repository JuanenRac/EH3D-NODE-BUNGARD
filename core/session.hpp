// =============================================================================
// EH3D-NODE-BUNGARD - core/session.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-BUNGARD - the rules of one control session: who may move the machine, and when the node stops.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
//
// The node is a thin pipe to the control unit of a CNC drilling and routing machine, so every rule that keeps the machine
// from moving by accident lives here, away from the hardware, where it is tested on a computer:
//  - nothing works before a Hello with the right token; a node with no token refuses control unless the build allows open control;
//  - bytes for the control unit are accepted only while the session is armed, and never more than the queue can hold;
//  - an armed session that goes quiet, or whose connection drops, is stopped: the queue is emptied and the drivers are
//    switched off, so a lost cable cannot leave the machine running the rest of a move;
//  - Abort does the same at once.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "frame.hpp"
#include "link_auth.hpp"
#include "token_brake.hpp"

namespace eh3d::bungard {

// The control unit can also run its own spindle: bytes of the stream write its output latches. What follows is read from the program that came with the
// machine and is NOT CONFIRMED on a machine: a byte with bit 7 set and bit 6 clear writes the first latch, whose bit 4 is the run bit of the spindle and
// bits 0-3 its speed level; 0xC0 (drivers off) goes to the other latch and does not reach them. This keeps the first latch as the bytes that went out on
// the line leave it, so a stop can release a run bit that the bytes set, and sends nothing when they never set it.
//
// A stop that empties the transmit FIFO of the chip (drivers_off() with `drop_unsent`) does not know how many of the last bytes reached the unit. The latch
// is then built with that depth as `window`: the run bit and the output that holds the chuck count as set when any of the last `window` bytes may have left
// them set, so a release is never withheld because the byte that would have released them was dropped.
constexpr std::size_t kTxFifoBytes = 128;   // the transmit FIFO of the UART of the ESP32-S3 and the ESP32-P4

class SpindleLatch {
 public:
  explicit SpindleLatch(std::size_t window = 0) : window_(window), since_run_(window + 1), since_aux_(window + 1) {}
  // The bytes handed to the line, in order (bytes dropped from the queue never count).
  void sent(const std::uint8_t* data, std::size_t n) {
    for (std::size_t i = 0; i < n; ++i) {
      if ((data[i] & 0xC0) == 0x80) latch_ = data[i];
      since_run_ = age(since_run_, kRun);
      since_aux_ = age(since_aux_, kAux);
    }
  }
  // True, with the byte to put on the line in `out`, when the run bit may be set: the run bit and the speed level go, the other outputs stay as they are
  // (one of them holds the chuck, and it is left on when it may be on). The byte counts as sent.
  bool release(std::uint8_t& out) {
    if (since_run_ > window_) return false;
    out = static_cast<std::uint8_t>(0x80 | (since_aux_ <= window_ ? kAux : 0));
    sent(&out, 1);
    return true;
  }

 private:
  static constexpr std::uint8_t kRun = 0x10, kAux = 0x20;
  // How many bytes ago the bit was last set in the latch (0: it is set now); no more than window_ + 1.
  std::size_t age(std::size_t since, std::uint8_t bit) const {
    if ((latch_ & bit) != 0) return 0;
    return since <= window_ ? since + 1 : since;
  }
  std::size_t window_, since_run_, since_aux_;
  std::uint8_t latch_ = 0x80;
};

// The line to the control unit as a stop writes it (the UART in the firmware, a stand-in in the tests).
class StopLine {
 public:
  virtual ~StopLine() = default;
  // Throws away the bytes that were handed to the line and have not left it.
  virtual void drop_unsent() = 0;
  virtual void write(std::uint8_t byte) = 0;
};

// The release of the control unit's own spindle, when the bytes sent may have set its run bit.
inline void release_spindle(StopLine& line, SpindleLatch& latch) {
  std::uint8_t byte = 0;
  if (latch.release(byte)) line.write(byte);
}

// Drivers off: 0xC0, then the release above. With `drop_unsent` the bytes still waiting on the line go first (`latch` must then have been built with the
// depth of that buffer as its window).
inline void drivers_off(StopLine& line, SpindleLatch& latch, bool drop_unsent) {
  if (drop_unsent) line.drop_unsent();
  line.write(0xC0);
  release_spindle(line, latch);
}

// What the spindle output of the node has done since the node started, whoever ordered it (a session, a queued command, a finished job, the panel): a connection that
// is new knows nothing of it, and the direction rules must not be passed by connecting again. Not thread safe: the firmware guards it with a mutex.
class SpindleMemory {
 public:
  void applied(std::uint32_t rpm, bool reverse, std::uint32_t now_ms) {
    if (rpm > 0) {
      turned_ = true;
      turning_ = true;
      reverse_ = reverse;
    } else if (turning_) {
      turning_ = false;
      stopped_ms_ = now_ms;
    }
  }
  // The node has just started: a spindle that was turning before a restart may still be coasting, in a direction nobody remembers. Until `settle_ms` have passed
  // no start is allowed, whichever way (the node does not take it for stopped on the strength of an output that is at rest only because it was reset).
  void booted(std::uint32_t now_ms, std::uint32_t settle_ms) {
    coast_until_ms_ = now_ms + settle_ms;
    coast_valid_ = settle_ms != 0;
  }
  // True, with the time (on the clock of the session) until which no start is allowed, while the wait after a restart is running.
  bool coasting_until(std::uint32_t now_ms, std::uint32_t& until_ms) const {
    if (!coast_valid_ || static_cast<std::int32_t>(coast_until_ms_ - now_ms) <= 0) return false;
    until_ms = coast_until_ms_;
    return true;
  }
  // True when the output has turned at least once and is stopped now: `reverse` the way it last turned, `stopped_ms` since when.
  bool stopped_since(bool& reverse, std::uint32_t& stopped_ms) const {
    if (!turned_ || turning_) return false;
    reverse = reverse_;
    stopped_ms = stopped_ms_;
    return true;
  }

 private:
  bool turned_ = false, turning_ = false, reverse_ = false;
  std::uint32_t stopped_ms_ = 0;
  std::uint32_t coast_until_ms_ = 0;
  bool coast_valid_ = false;
};

// What the session needs from the hardware (a stand-in in the tests, the UART in the firmware).
class Hardware {
 public:
  virtual ~Hardware() = default;
  virtual std::size_t queue_free() = 0;
  virtual bool enqueue(const std::uint8_t* data, std::size_t n) = 0;
  virtual void flush_queue() = 0;
  // The byte that switches the stepper drivers off (0xC0 for the Bungard control unit), sent ahead of the queue, followed by the release of the
  // control unit's own spindle when the bytes sent had set its run bit (see SpindleLatch).
  virtual void send_drivers_off() = 0;
  // Only that release (nothing when the run bit is not set).
  virtual void release_unit_spindle() = 0;
  virtual void set_dtr(bool on) = 0;
  // The spindle: speed in rpm (0 = stopped) and the direction. The firmware turns it into the 0-10 V speed signal and the direction outputs.
  virtual void set_spindle(std::uint32_t rpm, bool reverse) = 0;
  // A spindle command that waits in the queue: it is applied when the bytes queued before it have gone out.
  virtual bool spindle_event(std::uint32_t rpm, bool reverse) = 0;
  // Drops the spindle commands still waiting in the queue: a stop ordered now is not followed by an older start.
  virtual void drop_spindle_events() {}
  // What SpindleMemory says of the output (false: it has not turned, or it turns now). `stopped_ms` is on the clock of the session.
  virtual bool spindle_stopped_since(bool& reverse, std::uint32_t& stopped_ms) {
    (void)reverse;
    (void)stopped_ms;
    return false;
  }
  // The node started a moment ago (SpindleMemory::booted): true, with the time until which no spindle start is allowed.
  virtual bool spindle_coasting_until(std::uint32_t now_ms, std::uint32_t& until_ms) {
    (void)now_ms;
    (void)until_ms;
    return false;
  }
  // The program went away with the machine armed and the setting `link.finish_on_loss` on: asks the firmware to finish what it holds. False
  // when there is nothing left to finish (the session then stops the machine as usual).
  virtual bool begin_drain() = 0;
  // Ends the finishing at once (an Abort or a Disarm during it).
  virtual void abort_drain() = 0;
  // A frame for the program (Info, Error ...).
  virtual void reply(Type type, const std::uint8_t* payload, std::size_t n) = 0;
};

struct Settings {
  std::string token;           // empty: no token set
  bool allow_open = false;     // accept control with no token (a bench build only)
  std::uint32_t idle_ms = 3000;  // an armed session that sends nothing for this long is stopped
  std::uint32_t hello_timeout_ms = 5000;  // a connection that has not sent a good Hello after this long is closed; 0 is read as 5000, never no limit
  std::uint32_t max_bad_hellos = 5;       // a connection that sends this many wrong Hellos is closed; 0 = no limit
  std::uint32_t max_rpm = 24000;  // the speed of the spindle at full signal; 0 = this node has no spindle output
  std::uint32_t reverse_delay_ms = 3000;  // how long a spindle must have been stopped before it may turn the other way
  bool finish_on_loss = false;   // when the program goes away, finish the job already in the queue instead of stopping at once
  bool draining = false;         // the node is already finishing a job from an earlier connection
  bool machine_off = false;      // the pins of the machine are off (machine.pinout.enabled): nothing arms
  // accept the token in the clear (Hello) besides the proof (HelloMac). The node's own setting (machine.link.allow_plain_token) is off by default and is what the firmware
  // passes here; a Settings made in code keeps the old behaviour so the rules of the session are tested with either greeting.
  bool allow_plain_token = true;
  // the count of wrong tokens that outlives a connection (the firmware keeps one for the whole run); null: only the limit of one connection (max_bad_hellos) applies
  TokenBrake* brake = nullptr;
  // the softer count of wrong tokens from every address together (`brake` is then the one of this address); null: none
  TokenBrake* global_brake = nullptr;
};

// Time one byte takes on the line at 38400 baud 8N1 (10 bits), in microseconds: the filler bytes of a stream are the pauses of a job.
constexpr std::uint64_t kByteMicros = 10ull * 1000000ull / 38400ull;

struct Info {
  std::uint8_t major = 0, minor = 0, patch = 0;
  std::uint32_t baud = 38400;
  std::uint32_t queue_capacity = 0;
};

class Session {
 public:
  Session(Settings settings, Info info, Hardware& hw) : settings_(std::move(settings)), info_(info), hw_(hw), draining_(settings_.draining) {}

  bool authenticated() const { return authenticated_; }
  bool armed() const { return armed_; }
  bool draining() const { return draining_; }
  // The link must close this connection: no good Hello in time, or too many wrong ones.
  bool close_requested() const { return close_requested_; }
  std::uint32_t spindle_rpm() const { return spindle_rpm_; }
  std::uint8_t stop_on_home() const { return stop_mask_; }
  bool spindle_reverse() const { return spindle_reverse_; }

  // The nonce of this connection, sent to the program as the Challenge frame: call it once, when the connection opens, with a fresh random nonce.
  void challenge(const link_auth::Nonce& nonce) {
    nonce_ = nonce;
    challenged_ = true;
    hw_.reply(Type::Challenge, nonce_.data(), nonce_.size());
  }

  // Whether this session was opened with the proof of the token, so every frame of the program comes sealed.
  bool sealed() const { return sealed_; }

  void on_frame(const Frame& f, std::uint32_t now_ms) {
    if (sealed_ && f.type == Type::Sealed) {
      // one connection at a time: the opened frame is kept off the small stack of the link's task
      static Frame inner;
      std::uint8_t type = 0;
      std::size_t at = 0, n = 0;
      if (!link_auth::open(key_, next_counter_, f.payload.data(), f.length, type, at, n)) {
        if (!close_requested_) error(Error::BadSeal);
        close_requested_ = true;   // a frame somebody changed or sent again: nothing more is taken from this connection
        return;
      }
      ++next_counter_;
      inner.type = static_cast<Type>(type);
      inner.length = static_cast<std::uint16_t>(n);
      for (std::size_t i = 0; i < n; ++i) inner.payload[i] = f.payload[at + i];
      if (inner.type == Type::Hello || inner.type == Type::HelloMac || inner.type == Type::Sealed) { error(Error::BadFrame); return; }
      handle(inner, now_ms);
      return;
    }
    if (sealed_) { error(Error::NotSealed); return; }   // a session opened with the proof takes nothing in the clear
    if (f.type == Type::Sealed) { error(Error::NotAuthenticated); return; }
    handle(f, now_ms);
  }

 private:
  void handle(const Frame& f, std::uint32_t now_ms) {
    // The link closes this connection: what was already received behind the frame that decided it is not obeyed (the limit of wrong Hellos would otherwise count for nothing when
    // many of them, or a right one with orders behind it, arrive in one read). A program that was let in may still stop the machine.
    if (close_requested_ && !(authenticated_ && (f.type == Type::Abort || f.type == Type::Disarm))) return;
    if (f.type == Type::Hello) { hello(f, now_ms); return; }
    if (f.type == Type::HelloMac) { hello_mac(f, now_ms); return; }
    if (!authenticated_) { error(Error::NotAuthenticated); return; }
    last_ms_ = now_ms;
    now_ms_ = now_ms;
    if (draining_) {
      // finishing the job it holds: nothing new is taken; Abort and Disarm end it, a Ping is welcome
      switch (f.type) {
        case Type::Abort: case Type::Disarm: stop(); break;
        case Type::Ping: break;
        default: error(Error::Draining); break;
      }
      return;
    }
    switch (f.type) {
      case Type::Arm:
        if (estop_) { error(Error::EmergencyStop); break; }
        if (update_busy_) { error(Error::UpdateBusy); break; }
        if (settings_.machine_off) { error(Error::NotArmed); break; }
        armed_ = true;
        break;
      case Type::Disarm:
        armed_ = false;
        hw_.flush_queue();
        hw_.release_unit_spindle();   // the flush may have thrown away the bytes that stop it
        stop_spindle(true);
        stop_mask_ = 0;
        queued_rpm_ = 0;
        queued_stop_at_valid_ = false;
        enqueued_ = 0;
        break;
      case Type::Spindle: spindle(f); break;
      case Type::StopOnHome:
        if (f.length >= 1) stop_mask_ = f.payload[0] & 7; else error(Error::BadFrame);
        break;
      case Type::Dtr: if (f.length >= 1) hw_.set_dtr(f.payload[0] != 0); else error(Error::BadFrame); break;
      case Type::Write:
        if (estop_) { error(Error::EmergencyStop); break; }
        if (!armed_) { error(Error::NotArmed); break; }
        if (f.length > hw_.queue_free() || !hw_.enqueue(f.payload.data(), f.length)) error(Error::QueueFull);
        else enqueued_ += f.length;
        break;
      case Type::Abort: stop(); break;
      case Type::Ping: break;
      default: error(Error::BadFrame); break;
    }
  }

 public:
  // The lamps of the machine (HOME X 1, HOME Y 2, HOME Z 4, ENABLE 8, TOOL 16), read by the firmware every few milliseconds. When one of
  // the axes asked for with StopOnHome comes home, the rest of the queue (the surplus of the search) is dropped at once. The control
  // unit has already stopped the axis by itself: this only saves the wait.
  void on_inputs(std::uint8_t lamps) {
    if (stop_mask_ != 0 && (lamps & stop_mask_) != 0) {
      stop_mask_ = 0;
      hw_.flush_queue();
      stop_spindle(true);   // the flush may have thrown away a queued stop
      hw_.reply(Type::HomeSeen, &lamps, 1);
    }
  }

  // Call regularly (every tens of milliseconds).
  void on_tick(std::uint32_t now_ms) {
    now_ms_ = now_ms;
    if (!started_) { started_ = true; start_ms_ = now_ms; }
    // there is no "no limit" for the first Hello (0 is the default): a silent client must not hold the only link of the node for ever
    const std::uint32_t hello_limit = settings_.hello_timeout_ms == 0 ? 5000u : settings_.hello_timeout_ms;
    if (!authenticated_ && static_cast<std::uint32_t>(now_ms - start_ms_) > hello_limit) {
      if (!close_requested_) error(Error::NotAuthenticated);
      close_requested_ = true;
    }
    if (armed_ && static_cast<std::uint32_t>(now_ms - last_ms_) > settings_.idle_ms) {
      lose_the_program();
      error(Error::IdleTimeout);
    }
  }

  // An emergency stop that does not come over the link (the panel's stop button): everything stops now.
  void emergency_stop() { stop(); }

  // The panel's stop button: everything stops and a program that is logged in is told why, so that it does not take the disarm for its own.
  void panel_stop() {
    stop();
    if (authenticated_) error(Error::PanelStop);
  }

  // The emergency-stop input (core/estop_input.hpp): `pressed` is what EstopInput says now. The press stops everything at once and tells a program that is connected;
  // while it lasts nothing arms, writes or starts the spindle, and the program is answered EmergencyStop. Letting go of the button does not arm the machine again: the program must send Arm.
  void on_estop(bool pressed) {
    if (pressed && !estop_) {
      estop_ = true;
      stop();
      if (authenticated_) error(Error::EmergencyStop);
    } else if (!pressed) {
      estop_ = false;
    }
  }
  bool estop_active() const { return estop_; }

  // A new image is being installed: whatever moves stops, and the machine cannot be armed until it is over (the node restarts when it ends).
  void on_update_busy(bool busy) {
    if (busy && !update_busy_) stop();
    update_busy_ = busy;
  }

  // The connection to the program closed.
  void on_disconnect() {
    if (armed_) lose_the_program();
    authenticated_ = false;
    sealed_ = false;
  }

 private:
  // The brake on wrong tokens that outlives a connection: while it is locked the Hello is not even looked at.
  bool brake_locked(std::uint32_t now_ms) {
    const bool own = settings_.brake != nullptr && settings_.brake->locked(now_ms);
    const bool everybody = settings_.global_brake != nullptr && settings_.global_brake->locked(now_ms);
    if (!own && !everybody) return false;
    error(Error::Locked);   // the program is told the node is locked, so it waits instead of trying again
    return true;
  }

  void hello(const Frame& f, std::uint32_t now_ms) {
    if (settings_.token.empty() && !settings_.allow_open) { error(Error::OpenRefused); return; }
    if (brake_locked(now_ms)) return;
    if (!settings_.token.empty() && !settings_.allow_plain_token) {
      // the token in the clear could have been read by anybody on the network: only the proof is taken
      error(Error::PlainRefused);
      count_bad_hello(now_ms);
      return;
    }
    if (!settings_.token.empty()) {
      // constant-time comparison
      unsigned diff = static_cast<unsigned>(f.length != settings_.token.size());
      for (std::size_t i = 0; i < settings_.token.size(); ++i) {
        const std::uint8_t got = i < f.length ? f.payload[i] : 0;
        diff |= static_cast<unsigned>(got ^ static_cast<std::uint8_t>(settings_.token[i]));
      }
      if (diff != 0) {
        error(Error::BadToken);
        count_bad_hello(now_ms);
        return;
      }
    }
    accept(now_ms);
  }

  void count_bad_hello(std::uint32_t now_ms) {
    if (settings_.brake != nullptr) settings_.brake->failed(now_ms);
    if (settings_.global_brake != nullptr) settings_.global_brake->failed(now_ms);
    if (settings_.max_bad_hellos != 0 && ++bad_hellos_ >= settings_.max_bad_hellos) close_requested_ = true;
  }

  // The proof of the token: an HMAC of the nonce of this connection. The session that opens this way takes only sealed frames from then on.
  void hello_mac(const Frame& f, std::uint32_t now_ms) {
    if (settings_.token.empty()) { error(settings_.allow_open ? Error::BadFrame : Error::OpenRefused); return; }   // open control has no token to prove
    if (!challenged_ || authenticated_) { error(Error::NotAuthenticated); return; }
    if (brake_locked(now_ms)) return;
    const hash::Digest expected = link_auth::hello_mac(settings_.token, nonce_);
    if (f.length != link_auth::kMacBytes || !link_auth::same(expected.data(), f.payload.data(), link_auth::kMacBytes)) {
      error(Error::BadToken);
      count_bad_hello(now_ms);
      return;
    }
    key_ = link_auth::session_key(settings_.token, nonce_);
    next_counter_ = 1;
    sealed_ = true;
    accept(now_ms);
  }

  void accept(std::uint32_t now_ms) {
    if (settings_.brake != nullptr && !settings_.token.empty()) settings_.brake->succeeded();
    if (settings_.global_brake != nullptr && !settings_.token.empty()) settings_.global_brake->succeeded();
    authenticated_ = true;
    last_ms_ = now_ms;
    std::uint8_t p[11] = {info_.major, info_.minor, info_.patch};
    for (int i = 0; i < 4; ++i) p[3 + i] = static_cast<std::uint8_t>(info_.baud >> (8 * i));
    for (int i = 0; i < 4; ++i) p[7 + i] = static_cast<std::uint8_t>(info_.queue_capacity >> (8 * i));
    hw_.reply(Type::Info, p, sizeof p);
  }

  // The program is gone with the machine armed. By default everything stops; with `finish_on_loss` the node finishes what it holds.
  void lose_the_program() {
    if (settings_.finish_on_loss && hw_.begin_drain()) {
      draining_ = true;
      armed_ = false;
      stop_mask_ = 0;
      return;
    }
    stop();
  }

  void stop() {
    hw_.abort_drain();
    draining_ = false;
    queued_rpm_ = 0;
    queued_stop_at_valid_ = false;
    enqueued_ = 0;
    hw_.flush_queue();
    hw_.send_drivers_off();
    stop_spindle(true);
    stop_mask_ = 0;
    armed_ = false;
  }

  // The spindle never keeps turning when the machine is stopped, disarmed or the link is lost.
  // A start that went through the queue is applied by the writer, not by this session, so it counts too: it may be turning with spindle_rpm_ at 0.
  // `force` is for every way the machine is stopped: the order to stop goes to the hardware whatever this copy of the state says, so the stop never depends on the copy
  // being right (a stop is cheap and the same order twice does no harm).
  void stop_spindle(bool force = false) {
    if (!force && spindle_rpm_ == 0 && !queued_started_) return;
    const bool reverse = queued_started_ ? queued_reverse_ : spindle_reverse_;
    queued_started_ = false;
    spindle_rpm_ = 0;
    stopped_ms_ = now_ms_;
    stopped_valid_ = true;
    queued_rpm_ = 0;
    queued_stop_at_valid_ = false;   // stopped now: the pause before a start the other way is counted in time, not in queued bytes
    hw_.set_spindle(0, reverse);
  }

  // Whether the output itself has been stopped long enough to turn `reverse`. A stamp a little ahead of the session's time (set by another task) counts as just now.
  bool output_settled(bool reverse) {
    std::uint32_t until = 0;
    if (hw_.spindle_coasting_until(now_ms_, until)) return false;   // the node has just restarted: what the spindle did before is not known
    bool was = false;
    std::uint32_t since = 0;
    if (!hw_.spindle_stopped_since(was, since) || was == reverse) return true;
    const std::uint32_t passed = static_cast<std::uint32_t>(now_ms_ - since);
    return passed >= settings_.reverse_delay_ms && passed < 0xFFFF0000u;
  }

  // Whether the session's own stop is old enough for a start the other way.
  bool session_settled() const { return !stopped_valid_ || static_cast<std::uint32_t>(now_ms_ - stopped_ms_) >= settings_.reverse_delay_ms; }

  // Payload: rpm (u16 LE) and optionally the direction (0 forward, 1 reverse; left out: the last one used).
  void spindle(const Frame& f) {
    if (f.length < 2) { error(Error::BadFrame); return; }
    if (settings_.max_rpm == 0) { error(Error::NoSpindle); return; }
    std::uint32_t rpm = static_cast<std::uint32_t>(f.payload[0]) | (static_cast<std::uint32_t>(f.payload[1]) << 8);
    if (f.length >= 4 && (f.payload[3] & 1) != 0) { queued_spindle(rpm, f); return; }
    if (rpm == 0) {
      hw_.drop_spindle_events();   // a start still waiting in the queue must not follow this stop
      stop_spindle();
      return;
    }
    if (estop_) { error(Error::EmergencyStop); return; }
    if (!armed_) { error(Error::NotArmed); return; }
    // a start that came through the queue says which way the spindle turns
    const bool turning = spindle_rpm_ != 0 || queued_started_;
    const bool current = queued_started_ ? queued_reverse_ : spindle_reverse_;
    const bool reverse = f.length >= 3 ? f.payload[2] != 0 : current;
    if (turning && reverse != current) { error(Error::SpindleDirection); return; }
    if (!turning && ((reverse != current && !session_settled()) || !output_settled(reverse))) {
      error(Error::SpindleSettling);
      return;
    }
    queued_stop_at_valid_ = false;
    if (rpm > settings_.max_rpm) rpm = settings_.max_rpm;  // never above what the spindle was configured for
    spindle_rpm_ = rpm;
    spindle_reverse_ = reverse;
    queued_rpm_ = rpm;
    queued_reverse_ = reverse;
    hw_.set_spindle(rpm, reverse);
  }

  // A spindle command that waits in the queue and is applied when the bytes before it have gone out, so that a job can start and stop the spindle
  // in the right places and still run to its end when the program is gone. The direction rules are the same, judged on the commands queued so far:
  // no change of direction while the queued spindle turns, and the bytes between a queued stop and a start the other way (the pauses of the stream)
  // must last at least the settling time.
  void queued_spindle(std::uint32_t rpm, const Frame& f) {
    if (rpm != 0 && estop_) { error(Error::EmergencyStop); return; }
    if (!armed_) { error(Error::NotArmed); return; }
    const bool reverse = f.length >= 3 ? f.payload[2] != 0 : queued_reverse_;
    if (rpm == 0) {
      if (!hw_.spindle_event(0, queued_reverse_)) { error(Error::QueueFull); return; }
      if (queued_rpm_ != 0) { queued_stop_at_ = enqueued_; queued_stop_at_valid_ = true; }
      queued_rpm_ = 0;
      return;
    }
    if (reverse != queued_reverse_) {
      if (queued_rpm_ != 0) { error(Error::SpindleDirection); return; }
      if (queued_stop_at_valid_ && (enqueued_ - queued_stop_at_) * kByteMicros < static_cast<std::uint64_t>(settings_.reverse_delay_ms) * 1000ull) {
        error(Error::SpindleSettling);
        return;
      }
    }
    // no stop is waiting in the queue: the spindle may have been stopped just now, by this session or by an earlier one
    if (queued_rpm_ == 0 && !queued_stop_at_valid_ && ((!queued_started_ && reverse != spindle_reverse_ && !session_settled()) || !output_settled(reverse))) {
      error(Error::SpindleSettling);
      return;
    }
    if (rpm > settings_.max_rpm) rpm = settings_.max_rpm;
    if (!hw_.spindle_event(rpm, reverse)) { error(Error::QueueFull); return; }
    queued_started_ = true;
    queued_rpm_ = rpm;
    queued_reverse_ = reverse;
  }

  void error(Error e) {
    const std::uint8_t code = static_cast<std::uint8_t>(e);
    hw_.reply(Type::Error, &code, 1);
  }

  Settings settings_;
  Info info_;
  Hardware& hw_;
  bool authenticated_ = false;
  bool close_requested_ = false;
  bool challenged_ = false;
  bool sealed_ = false;
  link_auth::Nonce nonce_{};
  link_auth::Key key_{};
  std::uint32_t next_counter_ = 1;
  bool started_ = false;
  std::uint32_t start_ms_ = 0;
  std::uint32_t bad_hellos_ = 0;
  bool armed_ = false;
  std::uint32_t last_ms_ = 0;
  std::uint32_t now_ms_ = 0;
  std::uint8_t stop_mask_ = 0;
  std::uint32_t spindle_rpm_ = 0;
  bool queued_started_ = false;   // a start came through the queue and no stop has been ordered since
  bool spindle_reverse_ = false;
  std::uint32_t stopped_ms_ = 0;
  bool stopped_valid_ = false;
  bool draining_ = false;
  bool estop_ = false;         // the emergency-stop input is pressed
  bool update_busy_ = false;   // a new image is being installed
  // the spindle as it will be once the queue has gone out, and how many bytes have been queued since the machine was armed
  std::uint32_t queued_rpm_ = 0;
  bool queued_reverse_ = false;
  std::uint64_t enqueued_ = 0;
  std::uint64_t queued_stop_at_ = 0;
  bool queued_stop_at_valid_ = false;
};

}  // namespace eh3d::bungard
