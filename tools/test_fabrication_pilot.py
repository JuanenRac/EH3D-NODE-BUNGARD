#!/usr/bin/env python3
# =============================================================================
# EH3D-NODE-BUNGARD - tools/test_fabrication_pilot.py
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
# =============================================================================
"""Tests of fabrication_pilot.py with invented images; the run with the real eh3d-project program is not one of them."""
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import fabrication_pilot as pilot  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
BOARD = "s3-eth"


def fake_dist(folder: Path, app: bytes = b"APP" * 10) -> Path:
    stem = f"{pilot.NAME}-9.8.7-{BOARD}"
    files = {f"{stem}-app.bin": app, f"{stem}-complete.bin": b"\0" * 0x20000 + app, "THIRD_PARTY_NOTICES": b"idf | 5.5.5 | Apache-2.0\n"}
    files.update({f"{stem}-{part}.bin.sig": b"sig" for part in ("app", "complete")})
    for name, data in files.items():
        (folder / name).write_bytes(data)
    (folder / "SHA256SUMS").write_text("".join(f"{pilot.sha256(d)}  {n}\n" for n, d in files.items()), encoding="utf-8")
    return folder


class PilotTest(unittest.TestCase):
    def setUp(self):
        holder = tempfile.TemporaryDirectory()
        self.addCleanup(holder.cleanup)
        self.dist = fake_dist(Path(holder.name))
        self.offsets = pilot.partition_offsets((ROOT / "partitions.csv").read_text(encoding="utf-8"))
        self.rows = pilot.checklist_rows((ROOT / "docs" / "HARDWARE_CHECKLIST.md").read_text(encoding="utf-8"))
        self.texts = pilot.load_texts()

    def test_images_are_checked_against_their_sums(self):
        release = pilot.read_dist(self.dist, BOARD)
        self.assertEqual(release["version"], "9.8.7")
        pilot.check_layout(release, self.offsets)
        (self.dist / release["app"]).write_bytes(b"other")
        with self.assertRaises(pilot.PilotError):
            pilot.read_dist(self.dist, BOARD)

    def test_a_complete_image_without_the_application_is_refused(self):
        release = pilot.read_dist(self.dist, BOARD)
        release["files"][release["app"]] = b"different"
        with self.assertRaises(pilot.PilotError):
            pilot.check_layout(release, self.offsets)

    def test_firmware_states_each_image_as_it_is(self):
        release = pilot.read_dist(self.dist, BOARD)
        images = pilot.firmware_record(release, self.offsets, "abc")["targets"][0]["images"]
        self.assertEqual([i["address"] for i in images], [0, 0x20000])
        for image in images:
            data = release["files"][image["file"].removeprefix("images/")]
            self.assertEqual((image["size"], image["sha256"]), (len(data), pilot.sha256(data)))
        self.assertIn(f"write_flash 0x0 {release['complete']}", pilot.esptool_steps(release, self.offsets))

    def test_every_step_of_the_checklist_has_a_title_in_eight_languages(self):
        plan = pilot.test_record(self.texts, self.rows, BOARD)
        self.assertEqual(len(plan["steps"]), len(self.rows) + 3)
        titled = [s["title"] for s in plan["steps"]] + [s["title"] for s in pilot.assembly_record(self.texts)["steps"]]
        for title in titled + [self.texts["product"]["variant"]]:
            self.assertEqual(sorted(title), sorted(pilot.LANGUAGES))

    def test_the_simulated_lot_never_passes(self):
        release = pilot.read_dist(self.dist, BOARD)
        files = pilot.lot_files(release, pilot.test_record(self.texts, self.rows, BOARD), "id", "0" * 64)
        self.assertNotIn('"pass":true', files["units.jsonl"])
        self.assertNotIn('"verified":true', files["units.jsonl"])
        self.assertIn('"prototype":true', files["lot.json"])

    def test_an_output_inside_the_repository_is_refused(self):
        self.assertEqual(pilot.main(["--dist", str(self.dist), "--out", str(ROOT / "pilot-out")]), 2)
        self.assertFalse((ROOT / "pilot-out").exists())


if __name__ == "__main__":
    unittest.main()
