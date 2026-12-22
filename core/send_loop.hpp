// =============================================================================
// EH3D-NODE-BUNGARD - core/send_loop.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-BUNGARD - core/send_loop.hpp: sending a block of bytes down a socket without ever waiting for ever. GPL-3.0-or-later.
//
// A program that stops reading, or a cable that is cut half way, fills the buffer of the connection; a send that waits for room then waits for minutes, and
// while it does the loop of the link neither ticks the session (the idle timeout), nor the drain, nor answers the stop of the panel. Here the wait has a limit: when the
// bytes do not go out in `limit_ms`, the send gives up and the caller drops the connection, which stops the machine (or lets it finish what it holds) as any lost link does.
// The socket and the clock are passed in, so the rule is tested on a computer.
#pragma once

#include <cstddef>
#include <cstdint>

namespace eh3d::bungard {

/// The longest a send may wait once the machine is being stopped (the physical stop or the stop of the panel): the link's task must reach the stop of its session at once, so it does not
/// sit for the normal limit sending a status to a program that no longer reads. A send that does not finish in that time drops the connection, which stops the machine anyway.
constexpr std::uint32_t kStopSendLimitMs = 50;

/// The limit of a send: the normal one, or the short one while a stop is in progress (never longer than the normal one).
constexpr std::uint32_t send_limit_ms(bool stopping, std::uint32_t normal_ms) {
  return stopping && normal_ms > kStopSendLimitMs ? kStopSendLimitMs : normal_ms;
}

/// What one try to send gave: the bytes that went (`sent`), or that the connection has no room now (`again`), or that it failed (neither).
struct SendTry {
  long sent = -1;
  bool again = false;
};

/// Sends all `n` bytes with `try_send(data, n)`, waiting with `pause()` when there is no room, for at most `limit_ms` by `now_ms()`. False when it failed or ran out of time.
template <class TrySend, class Now, class Pause>
bool send_within(const std::uint8_t* data, std::size_t n, std::uint32_t limit_ms, TrySend try_send, Now now_ms, Pause pause) {
  const std::uint32_t started = now_ms();
  while (n > 0) {
    const SendTry r = try_send(data, n);
    if (r.sent > 0) {
      data += r.sent;
      n -= static_cast<std::size_t>(r.sent);
      continue;
    }
    if (!r.again) return false;
    if (static_cast<std::uint32_t>(now_ms() - started) >= limit_ms) return false;
    pause();
  }
  return true;
}

}  // namespace eh3d::bungard
