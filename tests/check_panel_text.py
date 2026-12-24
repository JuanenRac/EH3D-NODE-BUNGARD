#!/usr/bin/env python3
# =============================================================================
# EH3D-NODE-BUNGARD - tests/check_panel_text.py
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
# =============================================================================
"""Check the panel's texts: every row has the eight languages, every key the panel uses has a row, no row is unused, nothing names another project, and the packed panel fits.
Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.

Usage:  python tests/check_panel_text.py

The panel shows `e_<code>` for an error the node answers with and `p_<code>` next to a field the node refuses; a code without a row would reach the person as the bare code.
The codes are read from the C++ (`send_error(r, N, "code")`, `error = "code"` and the problem codes of the machine settings), so a new code cannot be added without its eight translations.
"""
import gzip
import json
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PANEL = ROOT / "panel"
LANGUAGES = 8
CODES = ["en", "es", "de", "fr", "it", "ja", "zh", "pt"]
LIMIT_BYTES = 120 * 1024   # the gzip of index.html, app.js (with text.js) and style.css (the summary, the Wi-Fi, the update from GitHub and the help made it grow past 90 KB)
FORBIDDEN = re.compile(r"armor|a\.r\.m\.o\.r|mqtt|zigbee|broker", re.I)
# the codes the machine settings answer with next to a field, and the ones the panel itself raises
MACHINE_PROBLEMS = ["out_of_range", "duplicate_pin", "reserved_pin", "not_a_number", "too_long", "required"]


def rows(text):
    found = {}
    for match in re.finditer(r"^  ([A-Za-z0-9_]+): \[(.*)\],?$", text, re.M):
        found[match.group(1)] = re.findall(r'"((?:[^"\\]|\\.)*)"', match.group(2))
    return found


def balanced_calls(source, name):
    """The text between the parentheses of every call of `name(` (a bare function, not a method)."""
    calls = []
    for match in re.finditer(r"(?<![\w.$])" + re.escape(name) + r"\(", source):
        depth, i, in_string = 1, match.end(), ""
        while i < len(source) and depth:
            c = source[i]
            if in_string:
                if c == "\\":
                    i += 1
                elif c == in_string:
                    in_string = ""
            elif c in "\"'`":
                in_string = c
            elif c == "(":
                depth += 1
            elif c == ")":
                depth -= 1
            i += 1
        calls.append(source[match.end():i - 1])
    return calls


def first_argument(call):
    """The text of a call up to its first top-level comma (a label may be chosen by a condition: `single ? "a" : "b"`)."""
    depth, in_string = 0, ""
    for i, c in enumerate(call):
        if in_string:
            if c == in_string:
                in_string = ""
        elif c in "\"'`":
            in_string = c
        elif c in "([{":
            depth += 1
        elif c in ")]}":
            depth -= 1
        elif c == "," and depth == 0:
            return call[:i]
    return call


def used_keys(app):
    """Every text key the panel names: inside t( ... ), the first argument of the field helpers, and the tables of pages, lamps and lines."""
    keys = set()
    for call in balanced_calls(app, "t"):
        keys |= set(re.findall(r'"([A-Za-z][A-Za-z0-9_]*)"', call))
    for helper in ("field", "pinField", "passwordField", "labelled"):
        for call in balanced_calls(app, helper):
            keys |= set(re.findall(r'"([A-Za-z][A-Za-z0-9_]*)"', first_argument(call)))
    keys |= set(re.findall(r'label: "([A-Za-z0-9_]+)"', app))
    keys |= set(re.findall(r'group: "([A-Za-z0-9_]+)"', app))
    keys |= set(re.findall(r'\["((?:lamp|line)[A-Za-z]+)", \d+', app))
    keys |= set(re.findall(r'\["(fVfd[A-Za-z]+)", "', app))   # the table of the bytes of the frames
    return keys


def check_rows(table, problems):
    for key, strings in table.items():
        if len(strings) != LANGUAGES:
            problems.append(f"{key}: {len(strings)} texts instead of {LANGUAGES}")
            continue
        for code, text in zip(CODES, strings):
            if not text.strip():
                problems.append(f"{key}: an empty text in {code}")
            if FORBIDDEN.search(text):
                problems.append(f"{key}: the text in {code} names something this node does not have ({FORBIDDEN.search(text).group(0)})")
        marks = [sorted(re.findall(r"\{\d+\}", text)) for text in strings]
        if any(m != marks[0] for m in marks):
            problems.append(f"{key}: the placeholders differ between the languages")


def check_languages(text, problems):
    listed = re.findall(r'\["([a-z]{2}(?:-[a-z]{2})?)", "[^"]+"\]', text.split("const L = {")[0])
    if listed != CODES:
        problems.append(f"LANGS lists {listed}, expected {CODES}")


def check_locales(problems):
    """The panel has the eight languages of the project and nothing else: no folder of other languages, no file of them, and nothing in the page asks for one."""
    if (PANEL / "locales").exists():
        problems.append("panel/locales exists: the panel has the eight languages of the table only")
    for name in ("app.js", "text.js", "index.html"):
        if "langs.js" in (PANEL / name).read_text(encoding="utf-8"):
            problems.append(f"panel/{name} asks for langs.js: there are no other languages")


def check_language_choice(text, app, problems):
    """The language the panel opens in: the former variants are their main languages, and a hostile or unknown text never selects anything but English (run with node when it is there)."""
    for needle in ('code === "pt-br"', 'code === "fr-ca"'):
        if needle not in app:
            problems.append(f"app.js does not read the former variant ({needle})")
    node = shutil.which("node")
    match = re.search(r"function pickLanguage\(preferred\) \{.*?\n\}\n", app.replace("\r\n", "\n"), re.S)
    langs = re.search(r"^const LANGS = .*;$", text.replace("\r\n", "\n"), re.M)
    if not (match and langs):
        problems.append("pickLanguage() or LANGS could not be found to be tried")
        return
    if not node:
        return   # the static checks above are all there is without node
    cases = [
        ("pt-br", "", "en-US", "pt"), ("PT-BR", "", "en-US", "pt"), ("fr-ca", "", "en-US", "fr"), ("FR-CA", "", "en-US", "fr"),
        ("pt", "", "en-US", "pt"), ("zh", "", "en-US", "zh"), ("ja", "", "en-US", "ja"), ("pl", "", "en-US", "en"), ("ru", "", "en-US", "en"),
        ("bg", "", "de-DE", "en"), ("", "", "de-DE", "de"), ("", "", "pt-BR", "pt"), ("", "", "zh-TW", "zh"), ("", "", "pl-PL", "en"), ("", "", "", "en"),
        ("", "fr-ca", "en-US", "fr"), ("", "pt-br", "en-US", "pt"), ("", "xx", "de-DE", "en"), (" pt", "", "de-DE", "en"), ("<script>", "", "de-DE", "en"),
        ("constructor", "", "de-DE", "en"), ("__proto__", "", "de-DE", "en"), ("pt-br\u0000x", "", "de-DE", "en"), ("e" * 5000, "", "de-DE", "en"),
    ]
    script = (langs.group(0) + "\nlet lang = 0;\nconst document = { documentElement: {} };\nlet stored = '', fail = false;\n"
              "const localStorage = { getItem: () => { if (fail) throw new Error('blocked'); return stored; } };\n"
              "let navigator = { language: 'en-US' };\n" + match.group(0) + "\n"
              "const out = [];\nfor (const [s, p, n] of " + json.dumps(cases) + ".map(c => c.slice(0, 3))) {\n"
              "  stored = s; navigator = { language: n }; pickLanguage(p || undefined);\n  out.push(LANGS[lang][0] + '/' + document.documentElement.lang);\n}\n"
              "fail = true; navigator = { language: 'it-IT' }; pickLanguage(undefined); out.push(LANGS[lang][0]);\n"
              "console.log(JSON.stringify(out));\n")
    try:
        done = subprocess.run([node, "-e", script], capture_output=True, text=True, timeout=60, check=False)
    except (OSError, subprocess.SubprocessError) as error:
        problems.append(f"node could not try the language choice: {error}")
        return
    if done.returncode != 0:
        problems.append(f"the language choice could not be run: {done.stderr.strip()[:300]}")
        return
    got = json.loads(done.stdout)
    for case, result in zip(cases, got, strict=False):
        if result != case[3] + "/" + case[3]:
            problems.append(f"the panel opens in {result} for stored={case[0][:20]!r} preferred={case[1]!r} browser={case[2]!r}, expected {case[3]}")
    if got[-1] != "it":
        problems.append(f"with the storage blocked the browser language is used: got {got[-1]}, expected it")


def check_firmware_codes(table, problems):
    """Every error code the firmware can answer with has its e_ row (when the firmware sources are there)."""
    codes = set()
    for name in ("web_server.cpp", "api_shared.cpp", "machine_api.cpp", "github_update.cpp"):
        source = ROOT / "main" / name
        if source.is_file():
            text = source.read_text(encoding="utf-8", errors="replace")
            codes |= set(re.findall(r'send_error\(r, \d+, "([a-z_0-9]+)"', text))
            codes |= set(re.findall(r'error = "([a-z_0-9]+)"', text))
            codes |= set(re.findall(r'finish_copy\("([a-z_0-9]+)"', text))
    codes = {c for c in codes if not c.endswith("_")}   # "http_" + status: chosen at run time
    for code in sorted(codes):
        if "e_" + code not in table:
            problems.append(f"the firmware answers \"{code}\" and the panel has no text e_{code}")
    # what the Wi-Fi station reports as its last error is told by the se_ rows
    network = ROOT / "main" / "network.cpp"
    stations = set()
    if network.is_file():
        stations = set(re.findall(r'error = "([a-z_0-9]+)"', network.read_text(encoding="utf-8", errors="replace")))
    for code in sorted(stations):
        if "se_" + code not in table and "e_" + code not in table:
            problems.append(f"the Wi-Fi code \"{code}\" has no text (se_{code} for the station, e_{code} for a search)")
    return len(codes) + len(stations)


def check_bodies(app, problems):
    """What a page paints, the node must be sent: a field that is edited and is not in the body shows no change and is lost (found for real with the backup Wi-Fi networks)."""
    match = re.search(r"const NETWORK_FIELDS = \[(.*?)\];", app, re.S)
    if not match:
        problems.append("app.js has no list NETWORK_FIELDS for the body of the network pages")
        return
    sent = set(re.findall(r'"([^"]+)"', match.group(1)))
    for painted in re.finditer(r'\bfield\("[A-Za-z0-9_]+", "cfg", (?:"([^"]+)"|base \+ "[^"]+")', app):
        path = painted.group(1) or "sta.backup"
        if path not in sent:
            problems.append(f"the network pages paint the field \"{path}\" and networkBody() does not send it")
    for path in sent:
        if not any(p.group(1) == path for p in re.finditer(r'\bfield\("[A-Za-z0-9_]+", "cfg", "([^"]+)"', app)) and path not in ("sta.backup", "ap.password", "sta.password"):
            problems.append(f"networkBody() sends \"{path}\" and no page paints it")
    if "function machineBody" in app:
        link = re.search(r"const link = \{(.*?)\};", app, re.S)
        keys = set(re.findall(r"(\w+):", link.group(1))) if link else set()
        brake = re.search(r'\[("brake[^\]]*)\]\.forEach', app)
        keys |= set(re.findall(r'"(\w+)"', brake.group(1))) if brake else set()
        sections = {"pinout", "stop", "uart", "lamps", "spindle", "rs485", "vfd", "estop", "update"}   # these go as they are read
        paths = [m.group(1) for m in re.finditer(r'\bfield\("[A-Za-z0-9_]+", "machine", "([^"]+)"', app)]
        paths += [m.group(1) for m in re.finditer(r'\bpinField\("[A-Za-z0-9_]+", "([^"]+)"', app)]
        for path in paths:
            head, _, rest = path.partition(".")
            if head == "link":
                if rest not in keys:
                    problems.append(f"the machine page paints \"{path}\" and machineBody() does not send it")
            elif head not in sections:
                problems.append(f"the machine page paints \"{path}\" and machineBody() does not send its section")


def main():
    problems = []
    text = (PANEL / "text.js").read_text(encoding="utf-8")
    app = (PANEL / "app.js").read_text(encoding="utf-8")
    table = rows(text)
    check_languages(text, problems)
    check_rows(table, problems)
    check_locales(problems)
    check_language_choice(text, app, problems)

    for name in ("index.html", "app.js", "style.css", "text.js"):
        body = (PANEL / name).read_text(encoding="utf-8")
        for match in re.finditer(r"armor|a\.r\.m\.o\.r", body, re.I):
            problems.append(f"panel/{name} mentions {match.group(0)}")
            break

    used = used_keys(app)
    for key in sorted(used):
        if key.endswith("_"):
            continue   # the start of a key chosen at run time
        if key not in table:
            problems.append(f"app.js uses the text \"{key}\" and text.js has no row for it")
    dynamic = ("e_", "p_", "se_", "reason", "help_", "navHelpTab_")   # chosen at run time from the code the node sends
    for key in sorted(table):
        if key not in used and not key.startswith(dynamic):
            problems.append(f"text.js has the row \"{key}\" and nothing uses it")
    for code in MACHINE_PROBLEMS:
        if "p_" + code not in table:
            problems.append(f"the machine settings can answer \"{code}\" and the panel has no text p_{code}")
    for code in ("too_many_attempts", "wrong_credentials", "unauthorized", "invalid", "other"):
        if "e_" + code not in table:
            problems.append(f"e_{code} is missing")
    codes = check_firmware_codes(table, problems)
    check_bodies(app, problems)

    packed = sum(len(gzip.compress(data, 9, mtime=0)) for data in (
        (PANEL / "index.html").read_bytes(),
        (PANEL / "text.js").read_bytes() + b"\n" + (PANEL / "app.js").read_bytes(),
        (PANEL / "style.css").read_bytes()))
    if packed > LIMIT_BYTES:
        problems.append(f"the packed panel is {packed} bytes, over the {LIMIT_BYTES} limit")

    if problems:
        print("PANEL_TEXT=FAIL")
        for problem in problems:
            print("  " + problem)
        return 1
    print(f"PANEL_TEXT=PASS {len(table)} rows in {LANGUAGES} languages, {len(used)} keys used, {codes} firmware error codes with a text, {packed} bytes packed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
