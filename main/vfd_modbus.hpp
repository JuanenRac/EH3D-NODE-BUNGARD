// =============================================================================
// EH3D-NODE-BUNGARD - main/vfd_modbus.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-BUNGARD - the spindle drive on the RS-485 line. Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
#pragma once

#include <cstdint>

#include "core/node_config.hpp"

namespace eh3d {

// Opens the RS-485 line (UART 2, 8N1, the driver-enable of the transceiver on the RTS pin) from the settings (machine.rs485, machine.vfd) and starts the task that talks to the drive. The first
// thing the task says to the drive is a stop. False, after logging why, when the line could not be set up.
bool vfd_start(const config::MachineSettings& machine);
// The order for the drive: speed in rpm (0 = stop) and direction. Safe to call from any task; does nothing when the drive is not in use.
void vfd_command(std::uint32_t rpm, bool reverse);
// True while the drive has not answered the last frames (the node never takes the spindle for stopped then).
bool vfd_fault();
// True when there is no drive on the line, or the drive has confirmed that it turns at nothing and nothing has been ordered since.
bool vfd_stopped();

}  // namespace eh3d
