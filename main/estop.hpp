// =============================================================================
// EH3D-NODE-BUNGARD - main/estop.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-BUNGARD - the physical emergency-stop input. Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#pragma once

#include "core/node_config.hpp"

namespace eh3d {

// Starts the task that reads the pin of the settings (machine.estop) every few milliseconds. Does nothing, and returns true, while the input is off (the default) or has no pin. A press
// sets the spindle to zero at once and tells the control link, which stops the queue and the drivers; the cut that does not depend on this firmware is the second contact of the button on
// the carrier board (docs/WIRING.md). False when the pin or the task could not be set up, or the input is on with no pin: the node then stays stopped.
bool estop_start(const config::EstopSetting& setting);
// True while the input counts as pressed (always false while it is off).
bool estop_pressed();

}  // namespace eh3d
