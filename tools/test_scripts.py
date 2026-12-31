# =============================================================================
# EH3D-NODE-BUNGARD - tools/test_scripts.py
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
# =============================================================================
"""The scripts of tools/ start: Node refuses a `#!` line that is not the first one of the file. Of the launchers only the wrapper is run, with a stand-in for the panel of the run: nothing is built."""
from __future__ import annotations

import os
import re
import shutil
import subprocess
import sys
import tempfile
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

class LauncherTests(unittest.TestCase):
    """build.bat and test.bat hand their run to tools/pretty_run.py: a failure there has to be the exit code of the script."""

    @unittest.skipUnless(sys.platform == "win32", "cmd.exe only")
    def test_a_failed_run_is_a_failed_script(self) -> None:
        for script in ("build.bat", "test.bat"):
            for wanted in (0, 1):
                with tempfile.TemporaryDirectory() as folder:
                    shutil.copy(TOOLS.parent / script, folder)
                    (Path(folder) / "tools").mkdir()
                    (Path(folder) / "tools" / "pretty_run.py").write_text(f"raise SystemExit({wanted})\n", encoding="utf-8")
                    env = {k: v for k, v in os.environ.items() if not k.upper().startswith("PRETTY_")}
                    env["NOPAUSE"] = "1"
                    run = subprocess.run(["cmd", "/d", "/c", str(Path(folder) / script)], env=env, stdin=subprocess.DEVNULL, capture_output=True, timeout=60,
                                         creationflags=subprocess.CREATE_NO_WINDOW)
                    self.assertEqual(run.returncode, wanted, script)

    def test_build_bat_keeps_the_code_of_a_failed_step(self) -> None:
        script = (TOOLS.parent / "build.bat").read_text(encoding="utf-8")
        self.assertNotIn("if errorlevel 1 goto :end", script)
        self.assertIn("exit /b %CODE%", script)


if __name__ == "__main__":
    unittest.main()
