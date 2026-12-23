// =============================================================================
// EH3D-NODE-BUNGARD - core/body_read.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-BUNGARD - core/body_read.hpp: the reading of a request body with a limit for the silence and a limit for the whole of it. Pure: tested on a computer (tests/test_release.cpp). GPL-3.0-or-later.
#pragma once
#include <cstddef>
#include <cstdint>

namespace eh3d::bodyread {

constexpr std::uint32_t kIdleMs = 15000;   // without a byte
constexpr std::uint32_t kTotalMs = 10000;  // for a whole small body (JSON, a signature): a client that sends a byte now and then must not keep the only task of the server

enum class Result { kDone, kStalled, kTooSlow, kClosed };

// `recv(at, want)` answers how many bytes it put at `at`, 0 when its own wait ended with nothing, less than 0 when the connection is gone.
template <class Recv, class Now>
Result read(std::size_t total, Recv recv, Now now_ms, std::uint32_t idle_ms = kIdleMs, std::uint32_t total_ms = kTotalMs) {
  std::size_t got = 0;
  const std::uint32_t start = now_ms();
  std::uint32_t last = start;
  while (got < total) {
    const int n = recv(got, total - got);
    if (n < 0) return Result::kClosed;
    const std::uint32_t now = now_ms();
    if (n == 0) {
      if (static_cast<std::uint32_t>(now - last) > idle_ms) return Result::kStalled;
    } else {
      got += static_cast<std::size_t>(n);
      last = now;
    }
    if (got < total && static_cast<std::uint32_t>(now - start) > total_ms) return Result::kTooSlow;
  }
  return Result::kDone;
}

}  // namespace eh3d::bodyread
