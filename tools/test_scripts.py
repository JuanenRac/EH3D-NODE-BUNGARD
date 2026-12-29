# =============================================================================
# EH3D-NODE-BUNGARD - tools/test_scripts.py
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
# =============================================================================
"""The scripts of tools/ start: Node refuses a `#!` line that is not the first one of the file. Nothing is run: it only reads the files."""
from __future__ import annotations

import re
import unittest
from pathlib import Path

TOOLS = Path(__file__).resolve().parent


class ShebangTests(unittest.TestCase):
    def test_a_shebang_is_only_on_the_first_line(self) -> None:
        for path in sorted(TOOLS.glob("*.mjs")):
            lines = path.read_text(encoding="utf-8").splitlines()
            late = [number for number, line in enumerate(lines, 1) if number > 1 and line.startswith("#!")]
            self.assertEqual(late, [], path.name)


class PanelMockTests(unittest.TestCase):
    """The stand-in node answers every section of the machine settings the panel reads; without one, the machine page stays blank."""

    def test_the_mock_has_every_section_the_machine_page_reads(self) -> None:
        panel = (TOOLS.parent / "panel" / "app.js").read_text(encoding="utf-8")
        wanted = set(re.findall(r'(?:pinField\("\w+", |field\("\w+", "machine", )"([a-z0-9_]+)\.', panel))
        mock = (TOOLS / "panel_mock.mjs").read_text(encoding="utf-8")
        document = mock.split("const machine = {", 1)[1].split("\n};", 1)[0]
        given = set(re.findall(r"^  ([a-z0-9_]+):", document.replace("\r", ""), re.MULTILINE))
        self.assertTrue(wanted)
        self.assertEqual(sorted(wanted - given), [])


if __name__ == "__main__":
    unittest.main()
