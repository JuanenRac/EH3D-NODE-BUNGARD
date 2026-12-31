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

    def test_the_stop_button_is_only_told_as_done_when_the_status_says_so(self) -> None:
        handler = source("main/web_server.cpp").split("post_machine_stop(httpd_req_t* r) {", 1)[1].split("\n}", 1)[0]
        self.assertNotIn('\\"stopped\\":true', handler)
        self.assertIn('.field("stopped", bungard::machine_stopped(', source("main/machine_api.cpp"))
        panel = source("panel/app.js")
        click = panel.split("async function stopMachine() {", 1)[1].split("\n}", 1)[0]
        self.assertNotIn('t("stStopped")', click)
        self.assertIn("if (m.stopped)", panel)

    def test_a_spindle_that_did_not_start_refuses_run_orders_and_is_a_fault(self) -> None:
        start = source("main/app_main.cpp").split("eh3d::vfd_start(machine);", 1)[1].split("subsystem_up", 1)[0]
        self.assertIn("eh3d::spindle_unavailable();", start)
        self.assertIn("return g_started && g_cfg.max_rpm > 0 ?", source("main/spindle.cpp"))
        self.assertIn("g_fault || (g_wanted && !g_running)", source("main/vfd_modbus.cpp"))

    def test_a_hung_task_of_the_machine_stops_it_and_restarts_without_waiting(self) -> None:
        guard = source("main/node_guard.cpp")
        self.assertIn("restart_cleanly(hung)", guard)
        self.assertIn("link_emergency_stop();", guard)
        self.assertLess(guard.index("restart_cleanly(hung)"), guard.index("link_emergency_stop();"))
        self.assertIn("!g_restart_cannot_wait && (link_state().armed", source("main/web_server.cpp"))
        watched = source("core/node_wiring.hpp")
        for file in sorted((ROOT / "main").glob("*.cpp")):
            for name in re.findall(r'expect_task\("(eh3d-[a-z-]+)"\)', file.read_text(encoding="utf-8")):
                self.assertIn(f'"{name}"', watched, file.name)

    def test_no_wifi_search_is_made_while_the_machine_is_armed(self) -> None:
        handler = source("main/web_server.cpp").split("get_wifi_scan(httpd_req_t* r) {", 1)[1].split("\n}", 1)[0]
        self.assertIn('if (link_state().armed || link_state().draining) return send_error(r, 409, "machine_armed");', handler)
        self.assertLess(handler.index("link_state().armed"), handler.index("wifi_scan_json"))

    def test_no_document_says_the_stop_input_is_still_to_be_built(self) -> None:
        for name, claim in (("docs/SCOPE.md", "No emergency-stop input yet"), ("docs/SCOPE.md", "signing key is still missing"), ("README.md", "Add the push-button input"),
                            ("README.md", "a push-button input for a physical stop"), ("docs/NODE_FIRMWARE.md", "upload in the panel is not checked")):
            self.assertNotIn(claim, (ROOT / name).read_text(encoding="utf-8"), name)
        self.assertNotIn("no setting reads it yet", (ROOT / "core/board_p4_pins.hpp").read_text(encoding="utf-8"))


class HttpsOnlyModeTests(unittest.TestCase):
    """In https mode the two routes of the server update, which ask for the key of the node, never answer over plain HTTP."""

    def test_the_plain_port_only_redirects(self) -> None:
        body = source("main/web_server.cpp").split("esp_err_t redirect_handler(httpd_req_t* r) {", 1)[1].split("\n}", 1)[0]
        self.assertNotIn("api_handler", body)
        self.assertNotIn("plain_http_serves", body)

    def test_without_the_https_server_the_update_routes_stay_closed(self) -> None:
        api = source("main/web_server.cpp").split("esp_err_t api_handler(httpd_req_t* r) {", 1)[1].split("\n}", 1)[0]
        self.assertIn('"https_required"', api)
        refusal = api.index('"https_required"')
        self.assertIn('(route == "server-update" || route == "server-update/image") && webpolicy::http_redirects(g_started_with.web) && !is_tls(r)', api[:refusal])
        self.assertLess(refusal, api.index("return get_server_update(r);"))
        self.assertLess(refusal, api.index("return post_server_update(r);"))


if __name__ == "__main__":
    unittest.main()
