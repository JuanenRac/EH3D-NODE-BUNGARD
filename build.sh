#!/usr/bin/env bash
# =============================================================================
# EH3D-NODE-BUNGARD - build.sh
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
# =============================================================================
# PRETTY_RUN_BEGIN
if [ -z "${PRETTY_RUN:-}" ] && [ -f "$(dirname "$0")/tools/pretty_run.py" ] && command -v python3 >/dev/null 2>&1; then
    NOPAUSE=1 PRETTY_RUN=1 exec python3 "$(dirname "$0")/tools/pretty_run.py" --wrap --mode "${PRETTY_MODE:-build}" -- bash "$0" "$@"
fi
# PRETTY_RUN_END
# Without the pretty runner (no python3) the window still waits before it closes; NOPAUSE=1 skips the wait.
if [ -z "${NOPAUSE:-}" ] && [ -t 0 ]; then trap 'printf "\nPress Enter to close..."; read -r _' EXIT; fi
# EH3D-NODE-BUNGARD: builds and runs the host tests of the core. The firmware itself is built with tools/build_node.sh.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host -C Debug --output-on-failure
