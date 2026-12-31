# =============================================================================
# EH3D-NODE-BUNGARD - tools/test_node_wiring.py
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
# =============================================================================
"""The wiring of the firmware that a computer cannot build: the sources are read and the order of what they do is checked. Nothing is compiled or run."""
from __future__ import annotations

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def source(name: str) -> str:
    """A file of the repository without its `//` comments."""
    text = (ROOT / name).read_text(encoding="utf-8")
    return re.sub(r"(?m)(?<!:)//.*$", "", text)


class StopAndDriveStateTests(unittest.TestCase):
    def test_the_status_tells_a_pressed_stop_and_a_silent_drive(self) -> None:
        api = source("main/machine_api.cpp")
        self.assertIn('.field("estop", link.estop)', api)
        self.assertIn('.field("drive_silent", now.drive_silent)', api)
        self.assertIn("bungard::status_flags(g_draining, g_estop.level(), eh3d::vfd_fault())", source("main/link_server.cpp"))
        panel = source("panel/app.js")
        self.assertIn('note(t("stEstop"), "bad")', panel)
        self.assertIn('note(t("stDriveSilent"), "bad")', panel)


if __name__ == "__main__":
    unittest.main()
