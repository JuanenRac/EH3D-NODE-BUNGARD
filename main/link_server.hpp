// =============================================================================
// EH3D-NODE-BUNGARD - main/link_server.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-BUNGARD - the TCP link to the program that drives the machine. Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#pragma once

#include <cstdint>

#include "core/node_config.hpp"

namespace eh3d {

struct LinkState {
  bool client = false;
  bool authenticated = false;
  bool armed = false;
  std::uint32_t spindle_rpm = 0;
  bool spindle_reverse = false;
  std::uint8_t lamps = 0;
  bool draining = false;   // the node is finishing the job it holds
  bool estop = false;      // the emergency-stop input is pressed (nothing arms or moves until it is released and the program arms again)
  bool locked = false;     // the brake on wrong tokens refuses every Hello for a while
};

// Starts the task that listens on the port of the settings (machine.link). One program at a time. The port and the queue size are taken now; the token and the rest are read at every connection.
bool link_start(const config::LinkSetting& setting);
LinkState link_state();
// Stops the machine now (queue emptied, spindle and drivers off), whoever is or is not connected. For the panel's stop button.
void link_emergency_stop();
// The level of the emergency-stop input (main/estop.cpp calls it every few milliseconds): true while it counts as pressed.
void link_set_estop(bool pressed);

}  // namespace eh3d
