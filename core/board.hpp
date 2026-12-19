// =============================================================================
// EH3D-NODE-BUNGARD - core/board.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-BUNGARD - picks the pin table of the chip the image is built for. No hardware.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
//
// The profile p4-eth (EH3D_BOARD_P4_ETH, the Waveshare ESP32-P4-ETH) takes core/board_p4_pins.hpp; the two ESP32-S3 profiles (s3-eth with EH3D_BOARD_S3_ETH, and s3-wifi) take
// core/board_s3.hpp, which is left exactly as it was. Whatever else needs a pin table includes this file and never a chip's own. The factory pins (the first values of the serial line,
// the lamps and the spindle of a node that has never been configured) are those of the chip's table; the ones of the ESP32-S3 are the values the first prototype was built with.
#pragma once

#if defined(EH3D_BOARD_P4_ETH)
#include "board_p4_pins.hpp"
#else
#include "board_s3.hpp"

namespace eh3d::board {

constexpr const char* kChip = "esp32s3";

// The ESP32-S3 tables have no pin that is offered with a warning (the P4 table has: GPIO24/25).
constexpr const char* pin_warning(int) { return ""; }

constexpr bool kHasWifi = true;

// The factory pins of the ESP32-S3 boards are those of the first prototype: the node drives them from the first start (machine.pinout.enabled).
constexpr bool kPinoutOnByDefault = true;

// The ESP32-S3 boards propose no pin for the emergency stop nor for the RS-485 line of a spindle drive: the input is off and the line unwired until a settings document says where (-1).
constexpr int kProposedEstop = -1;
constexpr int kProposedRs485Tx = -1;
constexpr int kProposedRs485Rx = -1;
constexpr int kProposedRs485De = -1;

constexpr int kFactoryUartTx = 17;
constexpr int kFactoryUartRx = 18;
constexpr int kFactoryUartDtr = 15;
constexpr int kFactoryUartDcd = 16;
constexpr int kFactoryUartRi = 21;
constexpr int kFactoryHomeX = 1;
constexpr int kFactoryHomeY = 2;
constexpr int kFactoryHomeZ = 7;
constexpr int kFactoryEnable = 8;
constexpr int kFactoryTool = 38;
constexpr int kFactorySpindlePwm = 4;
constexpr int kFactorySpindleFwd = 5;
constexpr int kFactorySpindleRev = 6;

}  // namespace eh3d::board
#endif
