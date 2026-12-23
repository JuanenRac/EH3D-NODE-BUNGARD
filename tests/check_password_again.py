#!/usr/bin/env python3
# =============================================================================
# EH3D-NODE-BUNGARD - tests/check_password_again.py
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
# =============================================================================
"""Check the wiring of the question for the password: every handler of the panel that saves settings, touches the users or resets the node asks before it does, and the panel knows how to answer.
Copyright (C) 2026 JuanenRac (Electro Hobby 3D). GPL-3.0-or-later.

The rules themselves are tested by test_password_again.cpp; the web server only builds for the chip, so its handlers are read here as text.

Usage:  python tests/check_password_again.py
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
# handler of main/web_server.cpp -> (the question it asks, the call that saves)
HANDLERS = {
    "put_config": ("may_save(", "api::put_config("),
    "put_machine": ("may_save(", "machine::put_settings("),
    "post_user": ("confirm_password(", "store::user_add("),
    "put_user": ("confirm_password(", "store::user_set_"),
    "put_account": ("confirm_password(", "store::user_set_password("),
    "post_factory_reset": ("confirm_password(", "store::factory_reset("),
}


def body_of(source, name):
    match = re.search(r"^esp_err_t " + name + r"\(httpd_req_t\* r[^)]*\) \{\n(.*?)^\}", source, re.M | re.S)
    return match.group(1) if match else ""


def main():
    server = (ROOT / "main" / "web_server.cpp").read_text(encoding="utf-8")
    panel = (ROOT / "panel" / "app.js").read_text(encoding="utf-8")
    problems = []
    for name, (question, saves) in HANDLERS.items():
        body = body_of(server, name)
        asked, saved = body.find(question), body.find(saves)
        if not body or saved < 0:
            problems.append(f"main/web_server.cpp: {name} or its save was not found")
        elif asked < 0 or asked > saved:
            problems.append(f"main/web_server.cpp: {name} saves without asking for the password first")
    if "password_again::before_try" not in body_of(server, "post_login"):
        problems.append("main/web_server.cpp: the sign-in does not use the limit that the question for the password uses")
    if re.search(r"ESP_LOG\w\([^;]*\bpassword\b[^;\"]*\)\s*;", server):
        problems.append("main/web_server.cpp: a password is written to the log")
    for route in (r'"POST", "users"', r'"PUT", "users/"', r'"POST", "factory-reset"'):
        if re.search(r"(?<![A-Za-z])api\(" + re.escape(route), panel):
            problems.append(f"panel/app.js: {route} is sent without the question for the password")
    if "password_again: password" not in panel:
        problems.append("panel/app.js: the panel does not send the password again")
    for problem in problems:
        print("PASSWORD_AGAIN=FAIL " + problem)
    if problems:
        return 1
    print("PASSWORD_AGAIN=PASS")
    return 0


if __name__ == "__main__":
    sys.exit(main())
