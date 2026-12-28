# =============================================================================
# EH3D-NODE-BUNGARD - tools/test_chip_profiles.py
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
# =============================================================================
"""The boards of the firmware and the chip each one is built for: the options of the two ESP32-S3 profiles are exactly what they always were (the split of the defaults into common, chip and board files loses and adds nothing), every board has its chip file, the build script and the manual workflow take the chip from the board, and a board that is experimental is not in the default set of the workflow. Nothing is built: it only reads the files."""
from __future__ import annotations

import re
import sys
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import check_sdkconfig  # noqa: E402

BOARDS = ("s3-eth", "s3-wifi", "p4-eth")
CHIPS = {"s3-eth": "esp32s3", "s3-wifi": "esp32s3", "p4-eth": "esp32p4"}


def read(path: str) -> str:
    return (ROOT / path).read_text(encoding="utf-8").replace("\r\n", "\n")


def effective(board: str) -> dict[str, str]:
    """What a build of the board asks for: the common defaults, those of the chip and those of the board, the later ones winning."""
    asked: dict[str, str] = {}
    for path in check_sdkconfig.defaults_files(board):
        asked.update(check_sdkconfig.wanted(path))
    return asked


def frozen() -> dict[str, dict[str, str]]:
    sections: dict[str, dict[str, str]] = {}
    current = ""
    for line in read("tests/testdata/sdkconfig_s3_expected.txt").splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        if line.startswith("["):
            current = line.strip("[]")
            sections[current] = {}
        else:
            key, value = line.split("=", 1)
            sections[current][key] = value
    return sections


class ChipProfiles(unittest.TestCase):
    def test_every_board_has_a_chip_and_a_file_of_it(self) -> None:
        for board in BOARDS:
            self.assertTrue((ROOT / f"sdkconfig.board.{board}").exists(), board)
            chip = check_sdkconfig.chip_of(board)
            self.assertEqual(chip, CHIPS[board])
            self.assertTrue((ROOT / f"sdkconfig.defaults.{chip}").exists(), chip)
            self.assertEqual(effective(board).get("CONFIG_IDF_TARGET"), f'"{chip}"', board)

    def test_the_s3_profiles_keep_exactly_their_options(self) -> None:
        expected = frozen()
        for board in ("s3-eth", "s3-wifi"):
            self.assertEqual(effective(board), expected[board], f"the options of {board} changed")

    def test_the_chip_files_hold_only_what_belongs_to_their_chip(self) -> None:
        common = check_sdkconfig.wanted(ROOT / "sdkconfig.defaults")
        for symbol in ("CONFIG_IDF_TARGET", "CONFIG_SPIRAM_MODE_OCT", "CONFIG_SPIRAM_SPEED_80M", "CONFIG_ESPTOOLPY_FLASHSIZE_16MB"):
            self.assertNotIn(symbol, common, f"{symbol} is a line of a chip, not a common one")
        p4 = check_sdkconfig.wanted(ROOT / "sdkconfig.defaults.esp32p4")
        self.assertNotIn("CONFIG_SPIRAM_MODE_OCT", p4)   # the octal PSRAM of the ESP32-S3 does not exist on the ESP32-P4
        self.assertNotIn("CONFIG_SPIRAM_SPEED_80M", p4)
        self.assertEqual(p4["CONFIG_IDF_TARGET"], '"esp32p4"')

    def test_each_board_sets_its_own_board_symbol_and_no_other(self) -> None:
        symbols = {"s3-eth": "CONFIG_EH3D_BOARD_S3_ETH", "s3-wifi": "CONFIG_EH3D_BOARD_S3_WIFI", "p4-eth": "CONFIG_EH3D_BOARD_P4_ETH"}
        for board, symbol in symbols.items():
            asked = effective(board)
            self.assertEqual(asked.get(symbol), "y", board)
            others = [s for s in symbols.values() if s != symbol and asked.get(s) == "y"]
            self.assertEqual(others, [], board)
        kconfig = read("main/Kconfig.projbuild")
        for symbol in symbols.values():
            self.assertIn("config " + symbol.removeprefix("CONFIG_"), kconfig)
        self.assertIn("EH3D_BOARD_P4_ETH=1", read("main/CMakeLists.txt"))

    def test_the_build_script_takes_the_chip_from_the_board(self) -> None:
        script = read("tools/build_node.sh")
        self.assertIn("p4-eth) CHIP=esp32p4", script)
        self.assertIn("s3-eth|s3-wifi) CHIP=esp32s3", script)
        self.assertIn("sdkconfig.defaults.$CHIP", script)
        self.assertIn("set-target $CHIP", script)
        self.assertIn("--chip $CHIP merge_bin", script)
        self.assertNotIn("set-target esp32s3", script)
        self.assertNotIn("--chip esp32s3", script)

    def test_the_workflow_takes_the_chip_from_the_board(self) -> None:
        workflow = read(".github/workflows/firmware-build.yml")
        self.assertIn("p4-*) chip=esp32p4", workflow)
        self.assertIn("s3-*) chip=esp32s3", workflow)
        self.assertIn("sdkconfig.defaults.$chip", workflow)
        self.assertIn('set-target "$chip"', workflow)
        self.assertIn('--chip "$chip" merge_bin', workflow)
        self.assertNotIn("set-target esp32s3", workflow)
        self.assertNotIn('"esp32s3"', workflow)

    def test_an_experimental_board_is_not_in_the_default_set(self) -> None:
        self.assertIn("EH3D-EXPERIMENTAL", read("sdkconfig.board.p4-eth"))
        for board in ("s3-eth", "s3-wifi"):
            self.assertNotIn("EH3D-EXPERIMENTAL", read(f"sdkconfig.board.{board}"))
        self.assertRegex(read(".github/workflows/firmware-build.yml"), r'if name not in experimental')

    def test_the_host_tests_build_the_three_profiles(self) -> None:
        cmake = read("tests/CMakeLists.txt")
        for target, define in (("test_board_s3_wifi", ""), ("test_board_s3_eth", "EH3D_BOARD_S3_ETH=1"), ("test_board_p4_eth", "EH3D_BOARD_P4_ETH=1")):
            self.assertIn(f"add_executable({target} test_board.cpp)", cmake)
            if define:
                self.assertRegex(cmake, rf"target_compile_definitions\({target} PRIVATE {re.escape(define)}\)")
        self.assertIn("add_executable(test_shared_p4 test_shared.cpp)", cmake)

    def test_the_p4_table_says_it_is_not_verified(self) -> None:
        header = read("core/board_p4_pins.hpp")
        self.assertIn("kPinTableVerified = false", header)
        for source in ("[ESP]", "[WS]", "[PROPOSAL]"):
            self.assertIn(source, header)


class BoardMarkTests(unittest.TestCase):
    def test_the_code_keeps_the_board_mark_in_the_image_and_the_build_looks_for_it(self) -> None:
        guard = (ROOT / "main" / "node_guard.cpp").read_text(encoding="utf-8")
        # the volatile pointer read in start() is what stops the linker from dropping the mark
        self.assertIn("const char* volatile g_board_mark = kBoardMark;", guard)
        self.assertIn("const char* mark = g_board_mark;", guard)
        self.assertIn("constexpr bool kRequireMark = true;", (ROOT / "core" / "board_mark.hpp").read_text(encoding="utf-8"))
        workflow = (ROOT / ".github" / "workflows" / "firmware-build.yml").read_text(encoding="utf-8")
        self.assertIn('test "$marks" = "EH3D-BOARD-MARK:$BOARD"', workflow)


if __name__ == "__main__":
    unittest.main()
