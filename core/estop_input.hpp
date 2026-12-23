// =============================================================================
// EH3D-NODE-BUNGARD - core/estop_input.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-BUNGARD - the emergency-stop input of the machine: what the level of a pin means, with no hardware.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
//
// The rules are the ones of a stop button wired the safe way (a closed loop that opens when it is pressed or when a wire breaks):
//  - the input is OFF by default (`enabled` false): a node without the carrier board has no pin to read, and a floating pin must not hold the node stopped;
//  - when it is on, the node starts as if the stop were pressed, and says "released" only after the pin has been in the released level for `release_ms`;
//  - a press is taken at the first reading, with no delay: a bounce can only make the node stop, never keep it running;
//  - the level that means "pressed" is a setting (`active_low`): from the factory the button is a normally closed (NC) contact to ground, so an open loop (a press or a broken
//    wire) reads high through the pull-up and counts as pressed; `active_low` true is for a normally open (NO) contact, which cannot tell a broken wire from a released button.
// The firmware reads the pin and hands the level in; the tests hand in a simulated pin.
#pragma once

#include <cstdint>

namespace eh3d::bungard {

struct EstopSettings {
  bool enabled = false;               // the input is read; off: the node does not look at any pin
  bool active_low = false;            // false (factory, NC contact): high = pressed, so a broken wire stops; true (NO contact): low = pressed
  std::uint32_t release_ms = 50;      // the released level must last this long before the stop counts as released
};

class EstopInput {
 public:
  explicit EstopInput(EstopSettings settings = {}) : settings_(settings) {}

  bool enabled() const { return settings_.enabled; }

  // `level_high` is what the pin reads now. Returns true while the stop counts as pressed. Call it every few milliseconds.
  bool update(bool level_high, std::uint32_t now_ms) {
    if (!settings_.enabled) return false;
    const bool pressed_level = settings_.active_low ? !level_high : level_high;
    if (pressed_level) {
      pressed_ = true;
      released_since_valid_ = false;
      return true;
    }
    if (!pressed_) return false;
    if (!released_since_valid_) {
      released_since_valid_ = true;
      released_since_ = now_ms;
    }
    if (static_cast<std::uint32_t>(now_ms - released_since_) >= settings_.release_ms) {
      pressed_ = false;
      released_since_valid_ = false;
    }
    return pressed_;
  }

  bool pressed() const { return settings_.enabled && pressed_; }

 private:
  EstopSettings settings_;
  bool pressed_ = true;   // unknown until the pin has been seen released: the safe side
  bool released_since_valid_ = false;
  std::uint32_t released_since_ = 0;
};

}  // namespace eh3d::bungard
