# EH3D-NODE-BUNGARD - tests/check_writer_wake.py
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
"""The task that writes to the control unit must be woken when something is queued, not look at the queue once per system tick.

A program that moves the Z axis sends one byte per step, a millisecond or so apart. A writer that sleeps a tick (10 ms) when the queue is
empty lets those bytes pile up and puts them on the line back to back, far faster than the motor can follow.
"""

import pathlib
import re
import sys

SOURCE = pathlib.Path(__file__).resolve().parents[1] / "main" / "central_uart.cpp"


def body(text: str, signature: str) -> str:
    """The text of the function that starts with `signature`, up to its closing brace at the start of a line."""
    found = re.search(re.escape(signature) + r".*?\n}\n", text, re.S)
    return found.group(0) if found else ""


def main() -> int:
    text = SOURCE.read_text(encoding="utf-8")
    problems = []
    writer = body(text, "void writer_task(void*)")
    if "ulTaskNotifyTake(" not in writer or "vTaskDelay(" in writer:
        problems.append("writer_task must wait for a notification, not sleep a fixed time")
    for signature in ("bool enqueue(", "bool enqueue_spindle_event("):
        if "wake_writer();" not in body(text, signature):
            problems.append(f"{signature}...) must call wake_writer()")
    if "xTaskNotifyGive(" not in body(text, "void wake_writer()"):
        problems.append("wake_writer() must notify the writer task")
    if not re.search(r"xTaskCreate\(writer_task,[^;]*&g_writer\)", text):
        problems.append("the handle of the writer task must be kept in g_writer")
    for problem in problems:
        print("FAIL:", problem)
    if not problems:
        print("the writer of the control unit is woken by what is queued")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
