#!/usr/bin/env python3
# =============================================================================
# EH3D-NODE-BUNGARD - tools/fabrication_pilot.py
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
# =============================================================================
"""The pilot of manufacture of this node in one .eh3d project (standard library only, plus the `eh3d-project` program).

It makes a project with the branches code, firmware, assembly, test and product from this repository and from the images
of a release that are already built (dist/release-X.Y.Z), exports the signed package of the profile "ems", simulates the
lot that a factory sends back and imports it. Nothing is compiled, flashed or sent anywhere, and no board is touched.
The signature keys are test keys made in the output folder; never give it the keys of the releases.

    python -I tools/fabrication_pilot.py --project-tool PATH/eh3d-project --dist dist/release-0.2.1 --out ../pilot

See docs/FABRICATION_PILOT.md.
"""
from __future__ import annotations

import argparse
import hashlib
import io
import json
import re
import shutil
import subprocess
import sys
import tarfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TEXTS_FILE = Path(__file__).resolve().parent / "fabrication_pilot_texts.json"
REPOSITORY = "https://github.com/JuanenRac/EH3D-NODE-BUNGARD"
NAME = "eh3d-node-bungard"
LANGUAGES = ["en", "es", "de", "fr", "it", "ja", "zh", "pt-PT"]
IDF_VERSION = "5.5.5"
LOT = "pilot-sim-1"
SIMULATED = "Simulated lot made by tools/fabrication_pilot.py: no board was assembled, programmed or tested."


class PilotError(Exception):
    """Something does not fit: nothing further is made."""


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def read_dist(dist: Path, board: str) -> dict:
    """The images of one board in a release folder, checked against its SHA256SUMS."""
    sums_file = dist / "SHA256SUMS"
    if not sums_file.is_file():
        raise PilotError(f"{sums_file} is not there: give the folder of a built release")
    sums = {}
    for line in sums_file.read_text(encoding="utf-8").splitlines():
        parts = line.split()
        if len(parts) == 2:
            sums[parts[1].lstrip("*")] = parts[0].lower()
    version = None
    for name in sums:
        found = re.fullmatch(rf"{NAME}-(\d+\.\d+\.\d+)-{re.escape(board)}-complete\.bin", name)
        if found:
            version = found[1]
    if version is None:
        raise PilotError(f"SHA256SUMS lists no complete image for the board {board}")
    files = {}
    wanted = [f"{NAME}-{version}-{board}-{part}.bin" for part in ("complete", "app")]
    wanted += [name + ".sig" for name in wanted] + ["THIRD_PARTY_NOTICES"]
    for name in wanted:
        path = dist / name
        if name not in sums or not path.is_file():
            raise PilotError(f"{name} is not in the release folder or not in its SHA256SUMS")
        data = path.read_bytes()
        if sha256(data) != sums[name]:
            raise PilotError(f"{name} does not have the SHA-256 that SHA256SUMS states")
        files[name] = data
    return {"version": version, "board": board, "files": files,
            "complete": f"{NAME}-{version}-{board}-complete.bin", "app": f"{NAME}-{version}-{board}-app.bin"}


def partition_offsets(table: str) -> dict:
    """The offsets of partitions.csv by name."""
    found = {}
    for line in table.splitlines():
        cells = [cell.strip() for cell in line.split(",")]
        if len(cells) >= 5 and not cells[0].startswith("#"):
            found[cells[0]] = int(cells[3], 0)
    return found


def check_layout(release: dict, offsets: dict) -> None:
    """The complete image must hold the application image at the offset of the first slot."""
    complete = release["files"][release["complete"]]
    app = release["files"][release["app"]]
    at = offsets.get("ota_0")
    if at is None or complete[at:at + len(app)] != app:
        raise PilotError("the complete image does not hold the application image at the offset of ota_0")


def inventory(notices: str) -> dict:
    """A CycloneDX list from the "Components" lines (name | version | licence) of the notices of the build."""
    components = []
    for line in notices.split("Copyright notices and licence texts")[0].splitlines():
        cells = [cell.strip() for cell in line.split("|")]
        if len(cells) == 3 and all(cells):
            name, version, licence = cells
            components.append({"type": "library", "name": name, "version": version,
                               "licenses": [{"expression": licence}]})
    if not components:
        raise PilotError("THIRD_PARTY_NOTICES lists no component")
    return {"bomFormat": "CycloneDX", "specVersion": "1.5", "version": 1, "components": components}


def checklist_rows(markdown: str) -> list:
    """The rows (step, what to do, what must happen) of the table "By hand" of the hardware checklist."""
    rows = []
    for line in markdown.splitlines():
        cells = [cell.strip() for cell in line.strip().strip("|").split("|")]
        if line.startswith("|") and len(cells) == 4 and re.fullmatch(r"\d+[a-z]?", cells[0]):
            rows.append((cells[0], cells[1], cells[2]))
    if not rows:
        raise PilotError("docs/HARDWARE_CHECKLIST.md has no step")
    return rows


def firmware_record(release: dict, offsets: dict, commit: str) -> dict:
    images = []
    for ident, key, address in (("complete", "complete", 0), ("app", "app", offsets["ota_0"])):
        name = release[key]
        data = release["files"][name]
        images.append({"id": ident, "file": f"images/{name}", "kind": "bin", "address": address,
                       "version": release["version"], "size": len(data), "sha256": sha256(data),
                       "source": {"revision": commit, "toolchain": [{"name": "ESP-IDF", "version": IDF_VERSION}]}})
    return {"schema": 1, "targets": [{
        "id": release["board"],
        "component": {"chip": "ESP32-S3", "reference": "U1"},
        "interface": "usb",
        "images": images,
        "steps": [{"kind": "check"}, {"kind": "write", "image": "complete"}, {"kind": "verify", "image": "complete"}],
    }]}


def esptool_steps(release: dict, offsets: dict) -> str:
    """The commands to program a new board by cable, with the file names of the package."""
    complete, app = release["complete"], release["app"]
    lines = [
        f"Board {release['board']}, ESP32-S3, 16 MB flash (DIO, 80 MHz). Version {release['version']}.",
        "Not tried on a board. COMx is the port of the board. Run these from the folder images/ of this branch.",
        "",
        "py -m pip install esptool",
        "py -m esptool --chip esp32s3 -p COMx flash_id",
        f"py -m esptool --chip esp32s3 -p COMx --after no_reset write_flash 0x0 {complete}",
        f"py -m esptool --chip esp32s3 -p COMx --after no_reset verify_flash 0x0 {complete}",
        "Then press RESET. Verify before the first start: the node writes its settings store afterwards.",
        "Writing the complete image erases the settings and users of the node.",
        "",
        "Contents of the complete image (address: what):",
        "0x0000: bootloader",
        "0x8000: partition table",
    ]
    lines += [f"0x{offsets[name]:x}: {name}" for name in ("nvs", "otadata", "phy_init")]
    lines += [f"0x{offsets['ota_0']:x}: application (the same bytes as {app})",
              "",
              f"{app} is for the Firmware page of the panel of a running node; do not write it at 0x0."]
    return "\n".join(lines) + "\n"


def load_texts() -> dict:
    return json.loads(TEXTS_FILE.read_text(encoding="utf-8"))


def assembly_record(texts: dict) -> dict:
    parts = [{"id": ident, "name": name, "quantity": quantity} for ident, name, quantity in (
        ("board", "Waveshare ESP32-S3-ETH (ESP32-S3R8, 16 MB flash, W5500)", 1),
        ("rs232", "MAX3232 RS-232 converter module, 3.3 V", 1),
        ("db9", "Straight DB9 cable (not null-modem)", 1),
        ("usb", "USB data cable", 1),
        ("npn", "NPN transistor for the lamp inputs", 5),
        ("r10k", "Resistor 10 kOhm", 7),
        ("pwm", "PWM to 0-10 V converter", 1),
        ("relay", "Relay or opto-coupler for FWD and REV", 2),
        ("estop", "Emergency stop button, normally closed contacts (two)", 1),
        ("opto", "Opto-coupler or protected input for the stop", 1),
    )]
    used = {"board": [("board", 1), ("usb", 1)], "rs232": [("rs232", 1), ("db9", 1)],
            "lamps": [("npn", 5), ("r10k", 5)], "spindle": [("pwm", 1), ("relay", 2), ("r10k", 2)],
            "stop": [("estop", 1), ("opto", 1)], "ground": []}
    steps = [{"id": ident, "title": texts["assembly"][ident],
              "parts": [{"id": part, "quantity": n} for part, n in need]} for ident, need in used.items()]
    return {"schema": 1, "parts": parts, "steps": steps}


def test_record(texts: dict, rows: list, board: str) -> dict:
    def step(ident: str, kind: str, text: str, **extra) -> dict:
        title = texts["test"].get(ident)
        if title is None:
            raise PilotError(f"tools/{TEXTS_FILE.name} has no title for the step {ident}: the checklist changed")
        return {"id": ident, "title": title, "kind": kind, "text": {"en": text}, "required": True, **extra}

    steps = [
        step("flash", "programming", "Write and verify the complete image with the commands of firmware/esptool_steps.txt.",
             instrument="pc", firmware={"target": board, "image": "complete"}),
        step("selftest-read", "automatic", "python tools/selftest.py --host NODE --token TOKEN --user admin --password PASS",
             instrument="pc"),
        step("selftest-active", "automatic",
             "The same command with --active: only wired to the machine, tool out, emergency stop in reach.", instrument="pc"),
    ]
    for number, do, expect in rows:
        extra = {"instrument": "analyser"} if number in ("15", "16") else {}
        steps.append(step(f"check-{number}", "manual", f"{do}\nExpected: {expect}", **extra))
    return {"schema": 1, "plan": {"id": "bungard-pilot", "version": 1},
            "instruments": [{"id": "pc", "name": "Computer with Python and esptool"},
                            {"id": "meter", "name": "Multimeter"},
                            {"id": "analyser", "name": "Logic analyser"}],
            "steps": steps}


def product_record(texts: dict, board: str) -> dict:
    languages = {"en": "", "es": "_spa", "de": "_deu", "fr": "_fra", "it": "_ita", "ja": "_jpn", "zh": "_zho", "pt-PT": "_por"}
    return {"schema": 1,
            "variants": [{"id": board, "name": texts["product"]["variant"]}],
            "manuals": [{"lang": lang, "url": f"{REPOSITORY}/blob/main/docs/WIRING_AND_FLASHING{suffix}.md"}
                        for lang, suffix in languages.items()],
            "support": {"url": f"{REPOSITORY}/issues"}}


def lot_files(release: dict, plan: dict, project_id: str, firmware_hash: str) -> dict:
    """What a factory would send back, marked as simulated: no unit passes and no step has a measured value."""
    image = release["files"][release["complete"]]
    units = []
    for number in (1, 2):
        units.append({"serial": f"SIM-{number:04d}", "result": "simulated", "operator": "SIM", "station": "SIM",
                      "programmed": [{"target": release["board"], "image": "complete", "sha256": sha256(image),
                                      "verified": False}],
                      "test": {"plan": plan["plan"]["id"], "version": plan["plan"]["version"],
                               "steps": [{"id": s["id"], "pass": False, "value": "not run"} for s in plan["steps"]]}})
    lot = {"schema": 1, "lot": LOT, "project_id": project_id, "prototype": True, "quantity": len(units),
           "built_from": {"firmware": firmware_hash}}
    dumps = lambda value: json.dumps(value, sort_keys=True, separators=(",", ":"))  # noqa: E731
    return {"lot.json": dumps(lot) + "\n",
            "units.jsonl": "".join(dumps(unit) + "\n" for unit in units),
            "issues.jsonl": dumps({"code": "simulated", "note": SIMULATED}) + "\n"}


# ----- files and programs ------------------------------------------------------------------------

def write(path: Path, data) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    if isinstance(data, bytes):
        path.write_bytes(data)
    else:
        if not isinstance(data, str):
            data = json.dumps(data, indent=2, ensure_ascii=False) + "\n"
        path.write_text(data, encoding="utf-8", newline="\n")


def git(*args: str) -> bytes:
    return subprocess.run(["git", "-C", str(ROOT), *args], check=True, capture_output=True, timeout=300).stdout


class Tool:
    def __init__(self, program: str):
        self.program = program

    def __call__(self, *args: str, expect: int = 0) -> str:
        done = subprocess.run([self.program, *args], capture_output=True, encoding="utf-8", errors="replace", stdin=subprocess.DEVNULL, timeout=600)
        if (done.returncode != 0) if expect == 0 else (done.returncode == 0):
            raise PilotError(f"eh3d-project {args[0]} {'failed' if expect == 0 else 'should have refused'} "
                             f"(exit {done.returncode}):\n{done.stdout}{done.stderr}")
        return done.stdout + done.stderr


def branch_hashes(tool: Tool, project: Path) -> tuple:
    info = json.loads(tool("info", str(project), "--json"))
    record = info.get("project", info)
    return record["id"], {line["id"]: line["hash"] for line in record["branches"]}


def run(args: argparse.Namespace) -> None:
    out = args.out.resolve()
    if out == ROOT or ROOT in out.parents:
        raise PilotError("--out must be outside the repository: it receives test keys and packages")
    if out.exists() and any(out.iterdir()):
        raise PilotError("--out must be empty or not exist: nothing is written over")
    tool = Tool(args.project_tool)
    release = read_dist(args.dist, args.board)
    ref = args.ref or f"v{release['version']}"
    commit = git("rev-parse", f"{ref}^{{commit}}").decode().strip()
    show = lambda name: git("show", f"{commit}:{name}").decode("utf-8")  # noqa: E731
    if json.loads(show("eh3d.project.json"))["version"] != release["version"]:
        raise PilotError(f"the sources at {ref} are not of version {release['version']}")
    offsets = partition_offsets(show("partitions.csv"))
    check_layout(release, offsets)
    texts = load_texts()
    notices = release["files"]["THIRD_PARTY_NOTICES"]
    components = inventory(notices.decode("utf-8"))

    work, keys = out / "work", out / "keys"
    keys.mkdir(parents=True)
    tool("keygen", str(keys / "owner.key"), "--no-password")
    tool("keygen", str(keys / "factory.key"), "--no-password")

    code = work / "code"
    source = code / "src" / "node-firmware"
    source.mkdir(parents=True)
    with tarfile.open(fileobj=io.BytesIO(git("archive", "--format=tar", commit))) as archive:
        archive.extractall(source, filter="data")
    write(code / "code.json", {"schema": 1, "projects": [{
        "id": "node-firmware", "name": f"{NAME} firmware", "revision": {"vcs": "git", "commit": commit},
        "build": {"toolchain": [{"name": "ESP-IDF", "version": IDF_VERSION}],
                  "command": f"tools/build_node.sh {release['board']}"}}]})
    write(code / "inventory.cdx.json", components)

    firmware = work / "firmware"
    for name, data in release["files"].items():
        write(firmware / ("images" if name != "THIRD_PARTY_NOTICES" else ".") / name, data)
    write(firmware / "firmware.json", firmware_record(release, offsets, commit))
    write(firmware / "esptool_steps.txt", esptool_steps(release, offsets))
    write(firmware / "inventory.cdx.json", components)

    plan = test_record(texts, checklist_rows(show("docs/HARDWARE_CHECKLIST.md")), release["board"])
    write(work / "assembly" / "assembly.json", assembly_record(texts))
    write(work / "test" / "test.json", plan)
    write(work / "test" / "HARDWARE_CHECKLIST.md", show("docs/HARDWARE_CHECKLIST.md"))
    write(work / "test" / "selftest.py", show("tools/selftest.py"))
    write(work / "product" / "product.json", product_record(texts, release["board"]))

    project = out / "pilot.eh3d"
    tool("new", str(project), "--name", f"{NAME} {release['board']} pilot")
    for branch in ("code", "firmware", "assembly", "test", "product"):
        tool("fabrication", "create", str(project), branch, str(work / branch))
    tool("fabrication", "validate", str(project))
    tool("verify", str(project), "--strict")

    package = out / "factory.eh3d"
    exported = tool("export", str(project), str(package), "--profile", "ems", "--key", str(keys / "owner.key"), "--yes")
    tool("verify", str(package), "--require-project-signature", "--pubkey", str(keys / "owner.key.pub"))
    received = out / "received-firmware"
    tool("extract-branch", str(package), "firmware", str(received))
    for name, data in release["files"].items():
        inside = received / ("images" if name != "THIRD_PARTY_NOTICES" else ".") / name
        if sha256(inside.read_bytes()) != sha256(data):
            raise PilotError(f"{name} in the package is not the file of dist")

    project_id, hashes = branch_hashes(tool, package)
    for name, text in lot_files(release, plan, project_id, hashes["firmware"]).items():
        write(work / "production" / "lots" / LOT / name, text)
    factory = work / "factory-work.eh3d"
    shutil.copyfile(package, factory)
    tool("fabrication", "create", str(factory), "production", str(work / "production"))
    returned = out / "return.eh3d"
    tool("export", str(factory), str(returned), "--profile", "return", "--key", str(keys / "factory.key"), "--yes")
    tool("import-results", str(project), str(returned), "--yes", expect=1)  # without the key of the factory: refused
    imported = tool("import-results", str(project), str(returned), "--pubkey", str(keys / "factory.key.pub"), "--yes")
    tool("fabrication", "validate", str(project))
    tool("verify", str(project), "--strict")

    report = [f"{NAME} {release['version']} {release['board']}, sources {commit}", SIMULATED, "",
              "Images of the package, equal to dist by SHA-256:"]
    report += [f"{sha256(data)}  {name}" for name, data in release["files"].items()]
    report += ["", "Export (ems):", exported.strip(), "", "Import of the simulated lot:", imported.strip(), ""]
    write(out / "PILOT_REPORT.txt", "\n".join(report))
    print(f"PILOT=PASS: {project.name}, {package.name}, {returned.name} and PILOT_REPORT.txt in {out}")


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description="Make the pilot .eh3d of manufacture of this node (simulation only).")
    parser.add_argument("--project-tool", default="eh3d-project", help="the eh3d-project program of EH3D-COMMON")
    parser.add_argument("--dist", type=Path, required=True, help="the folder of a built release (dist/release-X.Y.Z)")
    parser.add_argument("--out", type=Path, required=True, help="an empty folder outside the repository")
    parser.add_argument("--board", default="s3-eth", choices=["s3-eth"])
    parser.add_argument("--ref", help="the git reference of the sources (default: the tag of the version of dist)")
    try:
        run(parser.parse_args(argv))
    except (PilotError, OSError, subprocess.CalledProcessError, subprocess.TimeoutExpired) as error:
        print(f"PILOT=FAIL: {error}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
