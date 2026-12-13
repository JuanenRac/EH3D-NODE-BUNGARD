// =============================================================================
// EH3D-NODE-BUNGARD - core/token_brake.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-BUNGARD - the brake on wrong tokens across connections, with no hardware.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
//
// A connection that sends too many wrong Hellos is closed, but a guesser can open the next one at once. This keeps the count between connections:
// after `free_tries` wrong tokens in a row the node refuses every Hello for a wait that doubles with each further failure (up to `max_wait_ms`), and one right
// token puts everything back. The wait is not scattered: it is a rule of the node, not a way of spreading the load of many nodes.
#pragma once

#include <cstdint>

#include "backoff.hpp"

namespace eh3d::bungard {

class TokenBrake {
 public:
  constexpr TokenBrake(std::uint32_t free_tries = 5, std::uint32_t first_wait_ms = 1000, std::uint32_t max_wait_ms = 300000)
      : free_tries_(free_tries), wait_(first_wait_ms, max_wait_ms, 0) {}

  // True while the node must refuse every Hello without looking at it.
  bool locked(std::uint32_t now_ms) const { return locked_ && static_cast<std::int32_t>(until_ms_ - now_ms) > 0; }

  // A wrong token: past the free tries the node locks for a longer wait each time. 0 free tries = the brake is off.
  void failed(std::uint32_t now_ms) {
    if (free_tries_ == 0) return;
    if (failures_ < 0xFFFFFFFFu) ++failures_;
    if (failures_ < free_tries_) return;
    until_ms_ = now_ms + wait_.next(0);
    locked_ = true;
  }

  // The right token.
  void succeeded() {
    failures_ = 0;
    locked_ = false;
    wait_.reset();
  }

  std::uint32_t failures() const { return failures_; }

 private:
  std::uint32_t free_tries_;
  retry::Backoff wait_;
  std::uint32_t failures_ = 0;
  std::uint32_t until_ms_ = 0;
  bool locked_ = false;
};

}  // namespace eh3d::bungard
