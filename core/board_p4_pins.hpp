// =============================================================================
// EH3D-NODE-BUNGARD - core/board_p4_pins.hpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-BUNGARD - the board of the ESP32-P4 profile (p4-eth) and which GPIO pins of it may be given to the machine. No hardware.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
//
// One firmware, one pin table per chip: core/board.hpp includes this file for the profile `p4-eth` (EH3D_BOARD_P4_ETH) and core/board_s3.hpp for the two ESP32-S3 profiles. Both
// give the same names (kId, kName, kChip, kHasEthernet, pin_info, assignable, kFirstGpio, kLastGpio), so nothing else in the firmware names a chip.
//
//   p4-eth    the Waveshare ESP32-P4-ETH module: an ESP32-P4NRW32X (32 MB PSRAM stacked in the package), 32 MB flash, an IP101GRI Ethernet PHY on the RMII bus of the chip,
//             a USB-C socket on a CH343P USB-UART bridge (UART0), a microSD socket and two 2x20 pin headers. The ESP32-P4 has NO Wi-Fi and NO Bluetooth: the only way in is the cable.
//
// WHERE EACH FACT COMES FROM (nothing here was measured on a board; the table is NOT VERIFIED, see kPinTableVerified):
//   [ESP]  Espressif, "ESP32-P4 Series Datasheet" (v0.7), sections 2.3.4 Restrictions for GPIOs, 2.3.5 Peripheral Pin Assignment and 3 Boot Configurations:
//          the chip has GPIO 0..54; GPIO34..38 are strapping pins; GPIO24 and GPIO25 are the USB Serial/JTAG pair (GPIO26 and GPIO27 the full-speed USB pair);
//          GPIO2..5 are the JTAG pins; GPIO37 and GPIO38 are UART0. The flash has its own dedicated pins (FLASH_CS, FLASH_Q, ...), which are not GPIO.
//   [WS]   Waveshare, schematic "ESP32-P4-ETH-datasheet.pdf" and the page "ESP32-P4-ETH" of its documentation: the module exposes 27 GPIO on its headers; the RMII bus of the
//          IP101GRI uses GPIO28..31, 34, 35 and 49..52 (TXEN 49, TXD0 34, TXD1 35, CRS_DV 28, RXD0 29, RXD1 30, REF_CLK 50, MDC 31, MDIO 52, RESET 51); the CH343P is on GPIO37 and
//          GPIO38; the microSD socket and the audio part are on other pins of the chip. The text of the schematic confirms that those nets end on the PHY, but the pairing of each
//          net with each PHY pin is NOT confirmed against the drawing: do that, and measure it, before trusting a single pin.
//   [PROPOSAL]  the factory pins below (the serial line, the lamps, the spindle, the stop input) are a proposal, taken only among the pins that the module brings out on its headers
//          (GPIO 2-6, 14-23, 26, 27, 32, 33, 46-48 and 54). They are the default of a node that has never been configured, and every one of them is changed from the panel.
// Every pin that no source above names as free is offered to nobody (kOnBoard): a pin is reserved until a source says it is free, never the other way round.
#pragma once
#include <cstdint>

namespace eh3d::board {

constexpr bool kHasEthernet = true;
constexpr const char* kId = "p4-eth";
constexpr const char* kName = "Waveshare ESP32-P4-ETH";
constexpr const char* kChip = "esp32p4";

// false until the pin table has been checked against the drawing of the board and with a meter; the host tests keep it false on purpose, so that nobody reads this table as proven.
constexpr bool kPinTableVerified = false;

enum class PinUse : std::uint8_t {
  kFree,      // no special role
  kCaution,   // a strapping pin, the JTAG or full-speed USB pins: usable with care
  kReserved,  // taken by the board or by the chip: never offered
};

// The same reasons as the ESP32-S3 table, plus kOnBoard: something of the module (the 32 kHz crystal, the codec, the microSD socket, the USB-UART bridge) takes the pin or
// no source says that it is free.
enum class Reserved : std::uint8_t { kNone, kNoSuchPin, kFlash, kPsram, kUsb, kEthernet, kCamera, kOnBoard };

struct PinInfo {
  int gpio;
  PinUse use;
  Reserved reason;   // only meaningful for kReserved
  const char* note;  // "" or a short code: "jtag", "usb_fs", "boot" ... ("strapping" for the pins read at reset)
  bool on_header;
};

constexpr int kFirstGpio = 0;
constexpr int kLastGpio = 54;

constexpr PinInfo pin_info(int gpio) {
  if (gpio < kFirstGpio || gpio > kLastGpio) return {gpio, PinUse::kReserved, Reserved::kNoSuchPin, "", false};
  // the RMII bus of the Ethernet PHY [WS]; GPIO34 and GPIO35 are also strapping pins [ESP], and the PHY wins: a node with a cable never offers them
  if ((gpio >= 28 && gpio <= 31) || gpio == 34 || gpio == 35 || (gpio >= 49 && gpio <= 52)) return {gpio, PinUse::kReserved, Reserved::kEthernet, gpio == 34 || gpio == 35 ? "strapping" : "", false};
  // the native USB Serial/JTAG pair, the console of the node [ESP]; on the module they reach the header
  if (gpio == 24 || gpio == 25) return {gpio, PinUse::kReserved, Reserved::kUsb, "", true};
  // the USB-UART bridge of the module sits on UART0 (and 36..38 are strapping pins) [WS][ESP]
  if (gpio >= 36 && gpio <= 38) return {gpio, PinUse::kReserved, Reserved::kOnBoard, "strapping", false};
  // JTAG pins of the chip [ESP], on the header [WS]: free unless a JTAG probe is used
  if (gpio >= 2 && gpio <= 5) return {gpio, PinUse::kCaution, Reserved::kNone, "jtag", true};
  // the full-speed USB pair [ESP], on the header [WS]
  if (gpio == 26 || gpio == 27) return {gpio, PinUse::kCaution, Reserved::kNone, "usb_fs", true};
  // what the module brings out on its headers and no source gives a role [WS]
  if (gpio == 6 || (gpio >= 14 && gpio <= 23) || gpio == 32 || gpio == 33 || (gpio >= 46 && gpio <= 48) || gpio == 54) return {gpio, PinUse::kFree, Reserved::kNone, "", true};
  // all the rest (0, 1 on the 32 kHz crystal; 7..13 and 53 on the codec and its I2C; 39..45 on the microSD socket and its power switch): not brought out, or not known to be free
  return {gpio, PinUse::kReserved, Reserved::kOnBoard, "", false};
}

constexpr bool assignable(int gpio) { return pin_info(gpio).use != PinUse::kReserved; }

// ---- the factory pins of this board [PROPOSAL] ---------------------------------------------------------------------------------------------------

constexpr int kFactoryUartTx = 20;
constexpr int kFactoryUartRx = 21;
constexpr int kFactoryUartDtr = 22;
constexpr int kFactoryUartDcd = 23;
constexpr int kFactoryUartRi = 32;
constexpr int kFactoryHomeX = 2;
constexpr int kFactoryHomeY = 3;
constexpr int kFactoryHomeZ = 4;
constexpr int kFactoryEnable = 5;
constexpr int kFactoryTool = 6;
constexpr int kFactorySpindlePwm = 33;
constexpr int kFactorySpindleFwd = 46;
constexpr int kFactorySpindleRev = 47;
// The input of the emergency stop; no setting reads it yet (docs/NOT_YET.md).
constexpr int kProposedEstop = 48;

}  // namespace eh3d::board
