// =============================================================================
// EH3D-NODE-BUNGARD - tests/test_board.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// EH3D-NODE-BUNGARD - host tests of the board layer: each chip selects its own pin table, and the three board profiles (s3-wifi, s3-eth, p4-eth) build on a computer.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.
// The same file is built three times (tests/CMakeLists.txt): with EH3D_BOARD_P4_ETH, with EH3D_BOARD_S3_ETH and with neither (s3-wifi). Nothing here touches hardware.
#include <cstdio>
#include <string>

#include "../core/board.hpp"
#include "../core/board_mark.hpp"
#include "../core/node_config.hpp"

static int failures = 0;
static int checks = 0;
#define CHECK(condition)                                                              \
  do {                                                                                \
    ++checks;                                                                         \
    if (!(condition)) {                                                               \
      ++failures;                                                                     \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #condition);                \
    }                                                                                 \
  } while (0)

using namespace eh3d;
using board::PinUse;
using board::Reserved;

// what every profile has in common: a table whose rows are consistent, and the factory pins of the node that fall on pins the table offers
static void test_table_rules() {
  CHECK(board::kFirstGpio == 0 && board::kLastGpio > board::kFirstGpio);
  CHECK(!board::assignable(-1) && !board::assignable(board::kLastGpio + 1));
  CHECK(board::pin_info(board::kLastGpio + 1).reason == Reserved::kNoSuchPin);
  for (int gpio = board::kFirstGpio; gpio <= board::kLastGpio; ++gpio) {
    const board::PinInfo info = board::pin_info(gpio);
    CHECK(info.gpio == gpio);
    CHECK((info.use == PinUse::kReserved) == (info.reason != Reserved::kNone));
    CHECK((info.use == PinUse::kFree) == (std::string(info.note).empty() && info.use != PinUse::kReserved));
    CHECK(board::assignable(gpio) == (info.use != PinUse::kReserved));
  }
  // a node that has never been configured is valid on every profile, and none of its pins is shared or reserved
  const config::Settings s = config::default_settings("a1b2c3");
  CHECK(config::validate(s).empty() || !board::kHasEthernet);   // the board without a cable asks for a Wi-Fi network first (as before)
  const int pins[] = {board::kFactoryUartTx,   board::kFactoryUartRx,   board::kFactoryUartDtr,  board::kFactoryUartDcd,   board::kFactoryUartRi,
                      board::kFactoryHomeX,    board::kFactoryHomeY,    board::kFactoryHomeZ,    board::kFactoryEnable,    board::kFactoryTool,
                      board::kFactorySpindlePwm, board::kFactorySpindleFwd, board::kFactorySpindleRev};
  for (const int gpio : pins) CHECK(board::assignable(gpio));
  for (std::size_t i = 0; i < sizeof pins / sizeof pins[0]; ++i)
    for (std::size_t j = i + 1; j < sizeof pins / sizeof pins[0]; ++j) CHECK(pins[i] != pins[j]);
  // the settings take their defaults from the table of the chip
  CHECK(s.machine.uart.tx == board::kFactoryUartTx && s.machine.uart.rx == board::kFactoryUartRx && s.machine.uart.dtr == board::kFactoryUartDtr);
  CHECK(s.machine.uart.dcd == board::kFactoryUartDcd && s.machine.uart.ri == board::kFactoryUartRi);
  CHECK(s.machine.lamps.home_x == board::kFactoryHomeX && s.machine.lamps.home_y == board::kFactoryHomeY && s.machine.lamps.home_z == board::kFactoryHomeZ);
  CHECK(s.machine.lamps.enable == board::kFactoryEnable && s.machine.lamps.tool == board::kFactoryTool);
  CHECK(s.machine.spindle.pwm_pin == board::kFactorySpindlePwm && s.machine.spindle.fwd_pin == board::kFactorySpindleFwd && s.machine.spindle.rev_pin == board::kFactorySpindleRev);
}

#if defined(EH3D_BOARD_P4_ETH)

static void test_selects_p4() {
  CHECK(std::string(board::kId) == "p4-eth" && std::string(board::kChip) == "esp32p4" && board::kHasEthernet);
  CHECK(std::string(board::kName) == "Waveshare ESP32-P4-ETH");
  CHECK(std::string(EH3D_BOARD_MARK_TEXT) == "EH3D-BOARD-MARK:p4-eth");
  CHECK(board::kFirstGpio == 0 && board::kLastGpio == 54);   // the chip has GPIO 0..54 (datasheet), not 0..48 as the ESP32-S3
  // the table is a proposal, and says so
  CHECK(!board::kPinTableVerified);
  // the RMII bus of the PHY is never offered, nor are the strapping pins of the bridge
  for (const int gpio : {28, 29, 30, 31, 34, 35, 49, 50, 51, 52}) CHECK(board::pin_info(gpio).reason == Reserved::kEthernet && !board::assignable(gpio));
  // the USB Serial/JTAG pair is offered with a warning: giving it away costs the native USB console
  for (const int gpio : {24, 25}) CHECK(board::pin_info(gpio).use == PinUse::kCaution && board::assignable(gpio) && std::string(board::pin_info(gpio).note) == "usb_console");
  for (const int gpio : {36, 37, 38}) CHECK(!board::assignable(gpio) && std::string(board::pin_info(gpio).note) == "strapping");
  CHECK(std::string(board::pin_info(34).note) == "strapping" && std::string(board::pin_info(35).note) == "strapping");   // also RMII pins
  // what the module brings out on its headers is free, with care for the JTAG and full-speed USB pins
  for (const int gpio : {6, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 32, 33, 46, 47, 48, 54}) CHECK(board::pin_info(gpio).use == PinUse::kFree && board::pin_info(gpio).on_header);
  for (const int gpio : {2, 3, 4, 5}) CHECK(board::pin_info(gpio).use == PinUse::kCaution && std::string(board::pin_info(gpio).note) == "jtag");
  for (const int gpio : {26, 27}) CHECK(board::pin_info(gpio).use == PinUse::kCaution && std::string(board::pin_info(gpio).note) == "usb_fs");
  // a pin that no source says is free is not offered: the crystal, the codec, the microSD socket
  for (const int gpio : {0, 1, 7, 8, 9, 10, 11, 12, 13, 39, 40, 41, 42, 43, 44, 45, 53}) CHECK(board::pin_info(gpio).reason == Reserved::kOnBoard && !board::assignable(gpio));
  // none of the pins of the ESP32-S3 table carries over: GPIO 17 is a free header pin here, GPIO 38 belongs to the bridge
  CHECK(board::kFactoryUartTx == 20 && board::kFactoryHomeX == 2 && board::kFactoryTool == 6 && board::kProposedEstop == 48 && board::assignable(board::kProposedEstop));
}

#elif defined(EH3D_BOARD_S3_ETH)

static void test_selects_s3_eth() {
  CHECK(std::string(board::kId) == "s3-eth" && std::string(board::kChip) == "esp32s3" && board::kHasEthernet);
  CHECK(std::string(EH3D_BOARD_MARK_TEXT) == "EH3D-BOARD-MARK:s3-eth");
  CHECK(board::kLastGpio == 48);
  for (int gpio = 9; gpio <= 14; ++gpio) CHECK(board::pin_info(gpio).reason == Reserved::kEthernet && !board::assignable(gpio));   // the W5500
  for (const int gpio : {22, 23, 24, 25}) CHECK(board::pin_info(gpio).reason == Reserved::kNoSuchPin);
  CHECK(board::pin_info(19).reason == Reserved::kUsb && board::pin_info(20).reason == Reserved::kUsb);
  // the factory pins of the first prototype are the ones it was built with
  CHECK(board::kFactoryUartTx == 17 && board::kFactoryUartRx == 18 && board::kFactoryUartDtr == 15 && board::kFactoryUartDcd == 16 && board::kFactoryUartRi == 21);
  CHECK(board::kFactoryHomeX == 1 && board::kFactoryHomeY == 2 && board::kFactoryHomeZ == 7 && board::kFactoryEnable == 8 && board::kFactoryTool == 38);
  CHECK(board::kFactorySpindlePwm == 4 && board::kFactorySpindleFwd == 5 && board::kFactorySpindleRev == 6);
}

#else

static void test_selects_s3_wifi() {
  CHECK(std::string(board::kId) == "s3-wifi" && std::string(board::kChip) == "esp32s3" && !board::kHasEthernet);
  CHECK(std::string(EH3D_BOARD_MARK_TEXT) == "EH3D-BOARD-MARK:s3-wifi");
  CHECK(board::kLastGpio == 48);
  for (int gpio = 8; gpio <= 14; ++gpio) CHECK(board::assignable(gpio));
  CHECK(std::string(board::pin_info(43).note) == "usb_serial" && std::string(board::pin_info(48).note) == "led");
  CHECK(board::kFactoryUartTx == 17 && board::kFactoryHomeZ == 7 && board::kFactorySpindleRev == 6);
}

#endif

// the mark an image carries names its own board and nobody else's: the scanner accepts it on this profile and refuses the marks of the other two
static void test_mark_matches_board() {
  boardmark::Scanner own;
  own.feed(EH3D_BOARD_MARK_TEXT);
  own.end();
  CHECK(own.found() && own.board() == board::kId && boardmark::accept(boardmark::verdict(own, board::kId)));
  for (const char* other : {"s3-wifi", "s3-eth", "p4-eth"}) {
    if (std::string(other) == board::kId) continue;
    boardmark::Scanner scan;
    scan.feed((std::string(boardmark::kPrefix) + other).c_str());
    scan.end();
    CHECK(!boardmark::accept(boardmark::verdict(scan, board::kId)));
  }
}

int main() {
  test_table_rules();
#if defined(EH3D_BOARD_P4_ETH)
  test_selects_p4();
#elif defined(EH3D_BOARD_S3_ETH)
  test_selects_s3_eth();
#else
  test_selects_s3_wifi();
#endif
  test_mark_matches_board();
  std::printf("%d checks, %d failures\n", checks, failures);
  return failures == 0 ? 0 : 1;
}
