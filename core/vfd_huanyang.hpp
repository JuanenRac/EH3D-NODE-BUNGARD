// =============================================================================
// EH3D-NODE-BUNGARD - core/vfd_huanyang.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-BUNGARD - the spindle drive on the RS-485 line (Huanyang HY02D223B, Modbus RTU framing), with no hardware.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
//
// WHAT THIS IS AND WHAT IT IS NOT. The frames below are the ones the Huanyang family of drives answers on its RS-485 port: address, function, length, data and a CRC-16 of Modbus RTU
// (polynomial 0xA001, start 0xFFFF, low byte first). The function codes and the data bytes (0x03 control: 0x01 run forward, 0x11 run reverse, 0x08 stop; 0x05 frequency in 0.01 Hz;
// 0x04 read of a status value) are written from the public descriptions of the drive family and are NOT CONFIRMED against the manual of the HY02D223B: check them with the drive
// on the bench before the first start (evidence: simulator). The drive has to be set for communication (run command and frequency from the RS-485 port, address, speed and format of
// the line); the node never writes the parameters of the drive.
//
// The controller is a plain state machine: the firmware gives it the bytes that arrive and the time, and it says which frame to send. One frame is outstanding at a time. A stop is
// sent before anything else, and it is believed only once the drive, asked for its output frequency, says twice that it turns at nothing: an answer of an earlier order that arrives
// late looks like the answer of the stop. A drive that still turns is told to stop again; one that does not answer, or has not come down after `stop_confirm_ms`, is a fault, never
// taken for stopped. A run order that nobody answers is given up and not tried again until a new order of the program: the spindle never starts by itself when the line comes back.
#pragma once

#include <cstddef>
#include <cstdint>

namespace eh3d::bungard::vfd {

// CRC-16 of Modbus RTU.
inline std::uint16_t crc16(const std::uint8_t* data, std::size_t n) {
  std::uint16_t crc = 0xFFFF;
  for (std::size_t i = 0; i < n; ++i) {
    crc = static_cast<std::uint16_t>(crc ^ data[i]);
    for (int bit = 0; bit < 8; ++bit) crc = (crc & 1) != 0 ? static_cast<std::uint16_t>((crc >> 1) ^ 0xA001) : static_cast<std::uint16_t>(crc >> 1);
  }
  return crc;
}

constexpr std::size_t kMaxFrame = 12;

// A frame to send.
struct Frame {
  std::uint8_t bytes[kMaxFrame] = {};
  std::size_t length = 0;
};

namespace detail {
inline Frame seal(Frame f) {
  const std::uint16_t crc = crc16(f.bytes, f.length);
  f.bytes[f.length++] = static_cast<std::uint8_t>(crc & 0xFF);
  f.bytes[f.length++] = static_cast<std::uint8_t>(crc >> 8);
  return f;
}
}  // namespace detail

constexpr std::uint8_t kFunctionControl = 0x03;
constexpr std::uint8_t kFunctionRead = 0x04;
constexpr std::uint8_t kFunctionFrequency = 0x05;
constexpr std::uint8_t kRunForward = 0x01;
constexpr std::uint8_t kRunReverse = 0x11;
constexpr std::uint8_t kStopCommand = 0x08;
constexpr std::uint8_t kReadOutputFrequency = 0x01;   // the status value "output frequency", in 0.01 Hz

// The bytes a frame is made of; the values above unless the settings say otherwise (machine.vfd). None of them is confirmed against the manual.
struct FrameCodes {
  std::uint8_t control = kFunctionControl;
  std::uint8_t read = kFunctionRead;
  std::uint8_t frequency = kFunctionFrequency;
  std::uint8_t run_forward = kRunForward;
  std::uint8_t run_reverse = kRunReverse;
  std::uint8_t stop = kStopCommand;
  std::uint8_t read_frequency = kReadOutputFrequency;
};

inline Frame run_frame(std::uint8_t slave, bool reverse, const FrameCodes& codes = {}) {
  Frame f;
  f.bytes[0] = slave; f.bytes[1] = codes.control; f.bytes[2] = 0x01; f.bytes[3] = reverse ? codes.run_reverse : codes.run_forward; f.length = 4;
  return detail::seal(f);
}
inline Frame stop_frame(std::uint8_t slave, const FrameCodes& codes = {}) {
  Frame f;
  f.bytes[0] = slave; f.bytes[1] = codes.control; f.bytes[2] = 0x01; f.bytes[3] = codes.stop; f.length = 4;
  return detail::seal(f);
}
// `centihz`: the frequency to run at, in 0.01 Hz.
inline Frame frequency_frame(std::uint8_t slave, std::uint16_t centihz, const FrameCodes& codes = {}) {
  Frame f;
  f.bytes[0] = slave; f.bytes[1] = codes.frequency; f.bytes[2] = 0x02; f.bytes[3] = static_cast<std::uint8_t>(centihz >> 8); f.bytes[4] = static_cast<std::uint8_t>(centihz & 0xFF); f.length = 5;
  return detail::seal(f);
}
inline Frame read_frame(std::uint8_t slave, std::uint8_t what, const FrameCodes& codes = {}) {
  Frame f;
  f.bytes[0] = slave; f.bytes[1] = codes.read; f.bytes[2] = 0x03; f.bytes[3] = what; f.bytes[4] = 0x00; f.bytes[5] = 0x00; f.length = 6;
  return detail::seal(f);
}

// What a reply must be to count as the answer to `sent`: the same address and function, a good CRC, and the data the function says. A drive answers a control or a frequency
// frame with the same two bytes it was given plus its own echo, so only the address, the function and the CRC are demanded of them (the data of an echo is not relied upon).
inline bool reply_matches(const Frame& sent, const std::uint8_t* in, std::size_t n) {
  if (n < 4 || sent.length < 4) return false;
  const std::uint16_t crc = crc16(in, n - 2);
  if (in[n - 2] != static_cast<std::uint8_t>(crc & 0xFF) || in[n - 1] != static_cast<std::uint8_t>(crc >> 8)) return false;
  return in[0] == sent.bytes[0] && in[1] == sent.bytes[1];
}

// 0.01 Hz for a speed: `rpm` of `max_rpm` is the same share of `max_hz`. Never above the top, never below 0.
inline std::uint16_t centihz_for(std::uint32_t rpm, std::uint32_t max_rpm, std::uint32_t max_hz) {
  if (max_rpm == 0 || rpm == 0) return 0;
  if (rpm > max_rpm) rpm = max_rpm;
  const std::uint64_t value = (static_cast<std::uint64_t>(rpm) * max_hz * 100ull + max_rpm / 2) / max_rpm;
  return value > 0xFFFF ? static_cast<std::uint16_t>(0xFFFF) : static_cast<std::uint16_t>(value);
}

struct VfdSettings {
  std::uint8_t slave = 1;
  std::uint32_t max_rpm = 24000;     // the speed at `max_hz`
  std::uint32_t max_hz = 400;        // 24000 rpm = 400 Hz for the GDZ 80-2.2 spindle
  std::uint32_t reply_timeout_ms = 300;
  std::uint32_t tries = 3;           // sends of one frame before the drive is reported as not answering
  std::uint32_t poll_ms = 1000;      // how often the output frequency is asked for while the drive runs (0: never)
  std::uint32_t stop_poll_ms = 50;   // how often the output frequency is asked for while a stop is being confirmed
  std::uint32_t stop_confirm_ms = 15000;  // a drive still turning this long after the stop is a fault (the spindle coasts down for some seconds)
  FrameCodes codes;
};

// The line: the firmware writes the bytes out (switching the transceiver to send and back) and hands in what has arrived since the last call.
class Port {
 public:
  virtual ~Port() = default;
  virtual void write(const std::uint8_t* data, std::size_t n) = 0;
  virtual std::size_t read(std::uint8_t* out, std::size_t room) = 0;
};

class Controller {
 public:
  Controller(VfdSettings settings, Port& port) : s_(settings), port_(port) {}

  // The order of the node: speed (0 = stop) and direction. The newest order wins; a stop wins over everything.
  void command(std::uint32_t rpm, bool reverse) {
    want_rpm_ = rpm;
    want_reverse_ = reverse;
    want_stop_ = rpm == 0;
    stop_acknowledged_ = false;
    silent_ = false;
    stop_late_ = false;
    run_failed_ = false;
    if (want_stop_) {
      // a frame of an earlier order that is still waiting for its answer is given up: the stop goes out on the next tick
      if (waiting_ && step_ != Step::kStop) waiting_ = false;
      forget_run();
      restart_stop();
    } else {
      if (waiting_ && (step_ == Step::kStop || step_ == Step::kConfirm)) waiting_ = false;
      frequency_sent_ = false;
      if (running_reverse_ != reverse) running_sent_ = false;
    }
  }

  // True once the drive has stopped answering, a run order was given up or a stop could not be confirmed: the node tells the person and never assumes the spindle is at rest.
  bool fault() const { return silent_ || stop_late_ || run_failed_; }
  // True while the drive has confirmed a stop (it turns at nothing) and nothing has been ordered since.
  bool stopped() const { return want_stop_ && stop_acknowledged_; }
  // The last output frequency the drive reported, in 0.01 Hz (0 until it has).
  std::uint16_t output_centihz() const { return output_centihz_; }
  std::uint32_t frames_sent() const { return sent_count_; }

  // Call every few milliseconds with the clock in milliseconds.
  void tick(std::uint32_t now_ms) {
    collect(now_ms);
    if (still_turning_ && want_stop_ && static_cast<std::uint32_t>(now_ms - turning_ms_) < s_.stop_poll_ms) return;   // a spindle coasting down is not asked without pause
    still_turning_ = false;
    if (waiting_) {
      if (static_cast<std::uint32_t>(now_ms - sent_ms_) < s_.reply_timeout_ms) return;
      if (++attempt_ < s_.tries) { send_again(now_ms); return; }
      // no answer after the tries: the drive is not there (or not listening)
      waiting_ = false;
      silent_ = true;
      if (step_ == Step::kFrequency || step_ == Step::kRun) {
        // the run order is given up for good: from here the drive is told to stop until it says it has
        run_failed_ = true;
        want_stop_ = true;
        stop_acknowledged_ = false;
        forget_run();
      }
      if (want_stop_) restart_stop_frames();
      return;
    }
    if (want_stop_) {
      if (!stop_acknowledged_) {
        if (!stop_timed_) { stop_timed_ = true; stop_since_ms_ = now_ms; }
        if (static_cast<std::uint32_t>(now_ms - stop_since_ms_) >= s_.stop_confirm_ms) stop_late_ = true;
        if (!stop_answered_) { begin(Step::kStop, now_ms); return; }
        if (zero_reads_ == 0 || static_cast<std::uint32_t>(now_ms - last_poll_ms_) >= s_.stop_poll_ms) {
          last_poll_ms_ = now_ms;
          begin(Step::kConfirm, now_ms);
        }
        return;
      }
    } else {
      // frequency first, then the run command: the drive never starts at a speed that was not asked for
      if (!frequency_sent_) { begin(Step::kFrequency, now_ms); return; }
      if (!running_sent_) { begin(Step::kRun, now_ms); return; }
    }
    if (!want_stop_ && s_.poll_ms != 0 && static_cast<std::uint32_t>(now_ms - last_poll_ms_) >= s_.poll_ms) {
      last_poll_ms_ = now_ms;
      begin(Step::kPoll, now_ms);
    }
  }

 private:
  enum class Step { kNone, kStop, kConfirm, kFrequency, kRun, kPoll };

  void forget_run() {
    frequency_sent_ = false;
    running_sent_ = false;
  }
  void restart_stop_frames() {
    stop_answered_ = false;
    zero_reads_ = 0;
  }
  // a new stop order: the time it has to be confirmed starts again
  void restart_stop() {
    restart_stop_frames();
    stop_timed_ = false;
  }

  void begin(Step step, std::uint32_t now_ms) {
    step_ = step;
    switch (step) {
      case Step::kStop: frame_ = stop_frame(s_.slave, s_.codes); break;
      case Step::kFrequency: frame_ = frequency_frame(s_.slave, centihz_for(want_rpm_, s_.max_rpm, s_.max_hz), s_.codes); break;
      case Step::kRun: frame_ = run_frame(s_.slave, want_reverse_, s_.codes); break;
      case Step::kConfirm:
      case Step::kPoll: frame_ = read_frame(s_.slave, s_.codes.read_frequency, s_.codes); break;
      case Step::kNone: return;
    }
    attempt_ = 0;
    waiting_ = true;
    send_again(now_ms);
  }

  void send_again(std::uint32_t now_ms) {
    port_.write(frame_.bytes, frame_.length);
    ++sent_count_;
    sent_ms_ = now_ms;
    rx_n_ = 0;
  }

  void collect(std::uint32_t now_ms) {
    if (!waiting_) {   // bytes nobody asked for are thrown away
      std::uint8_t trash[16];
      while (port_.read(trash, sizeof trash) > 0) {}
      return;
    }
    const std::size_t got = port_.read(rx_ + rx_n_, sizeof rx_ - rx_n_);
    rx_n_ += got;
    if (rx_n_ == 0 || !reply_matches(frame_, rx_, rx_n_)) {
      if (rx_n_ >= sizeof rx_) rx_n_ = 0;   // garbage that fills the buffer is dropped
      return;
    }
    const bool reading = step_ == Step::kPoll || step_ == Step::kConfirm;
    if (step_ == Step::kConfirm && rx_n_ < 8) return;   // the value has not come in whole
    waiting_ = false;
    silent_ = false;
    if (reading && rx_n_ >= 8) output_centihz_ = static_cast<std::uint16_t>((rx_[4] << 8) | rx_[5]);
    switch (step_) {
      case Step::kStop: stop_answered_ = true; forget_run(); break;
      case Step::kConfirm:
        if (output_centihz_ != 0) {
          restart_stop_frames();   // still turning (or the stop never arrived): it is told again
          still_turning_ = true;
          turning_ms_ = now_ms;
        } else if (++zero_reads_ >= 2) {
          stop_acknowledged_ = true;
          stop_late_ = false;
        }
        break;
      case Step::kFrequency: frequency_sent_ = true; break;
      case Step::kRun: running_sent_ = true; running_reverse_ = want_reverse_; break;
      case Step::kPoll: break;
      case Step::kNone: break;
    }
    rx_n_ = 0;
    step_ = Step::kNone;
  }

  VfdSettings s_;
  Port& port_;
  std::uint32_t want_rpm_ = 0;
  bool want_reverse_ = false;
  bool want_stop_ = true;           // the node starts with the spindle stopped; whether the drive agrees is learned by sending the stop first
  bool stop_acknowledged_ = false;
  bool frequency_sent_ = false;
  bool running_sent_ = false;
  bool running_reverse_ = false;   // the direction of the last run command the drive confirmed
  bool silent_ = false;            // the last frame was not answered
  bool stop_late_ = false;         // the stop has not been confirmed in time
  bool run_failed_ = false;        // a run order was given up; only a new order clears it
  bool stop_answered_ = false;     // the drive answered the stop frame: its frequency is being asked for
  bool stop_timed_ = false;
  bool still_turning_ = false;
  std::uint32_t turning_ms_ = 0;
  std::uint32_t stop_since_ms_ = 0;
  std::uint32_t zero_reads_ = 0;
  bool waiting_ = false;
  Step step_ = Step::kNone;
  Frame frame_;
  std::uint32_t attempt_ = 0;
  std::uint32_t sent_ms_ = 0;
  std::uint32_t last_poll_ms_ = 0;
  std::uint32_t sent_count_ = 0;
  std::uint16_t output_centihz_ = 0;
  std::uint8_t rx_[16] = {};
  std::size_t rx_n_ = 0;
};

}  // namespace eh3d::bungard::vfd
