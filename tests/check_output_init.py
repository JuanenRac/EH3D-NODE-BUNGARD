#!/usr/bin/env python3
# EH3D-NODE-BUNGARD - guard of the start of the run lines of the spindle: reads main/spindle.cpp (nothing is compiled) and fails when out_init() turns a pin into an output
# before it has written the inactive level, which with active-low outputs would drive "run" for a moment while the node starts.
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def body(text: str, name: str) -> str:
    """The body of the function `void <name>(...)` of a C++ file (braces counted)."""
    m = re.search(rf"\bvoid {name}\([^)]*\)\s*{{", text)
    if not m:
        return ""
    depth, i = 1, m.end()
    while i < len(text) and depth:
        depth += {"{": 1, "}": -1}.get(text[i], 0)
        i += 1
    return text[m.end():i - 1]


def problems(text: str) -> list[str]:
    code = body(text, "out_init")
    if not code:
        return ["main/spindle.cpp: out_init() is not there"]
    config = code.find("gpio_config(")
    level = code.find("out_level(")
    if config < 0:
        return ["main/spindle.cpp: out_init() does not configure the pin"]
    if level < 0 or level > config:
        return ["main/spindle.cpp: out_init() must write the inactive level (out_level) before gpio_config() makes the pin an output"]
    return []


def main() -> int:
    found = problems((ROOT / "main" / "spindle.cpp").read_text(encoding="utf-8"))
    for p in found:
        print(p)
    print("OUTPUT_INIT=" + ("FAIL" if found else "PASS"))
    return 1 if found else 0


if __name__ == "__main__":
    sys.exit(main())
