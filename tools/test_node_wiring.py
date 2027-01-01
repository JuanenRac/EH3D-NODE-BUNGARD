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
        self.assertLess(handler.index("link_state().armed"), handler.index("wifi_scan_task"))

    def test_a_wifi_search_does_not_hold_the_task_of_the_web_server(self) -> None:
        web = source("main/web_server.cpp")
        handler = web.split("get_wifi_scan(httpd_req_t* r) {", 1)[1].split("\n}", 1)[0]
        self.assertNotIn("wifi_scan_json", handler)
        self.assertIn("httpd_req_async_handler_begin(r, &later)", handler)
        task = web.split("void wifi_scan_task(void* arg) {", 1)[1].split("\n}", 1)[0]
        self.assertIn("api::wifi_scan_json(data, error)", task)
        self.assertIn("httpd_req_async_handler_complete(r);", task)

    def test_no_document_says_the_stop_input_is_still_to_be_built(self) -> None:
        for name, claim in (("docs/SCOPE.md", "No emergency-stop input yet"), ("docs/SCOPE.md", "signing key is still missing"), ("README.md", "Add the push-button input"),
                            ("README.md", "a push-button input for a physical stop"), ("docs/NODE_FIRMWARE.md", "upload in the panel is not checked")):
            self.assertNotIn(claim, (ROOT / name).read_text(encoding="utf-8"), name)
        self.assertNotIn("no setting reads it yet", (ROOT / "core/board_p4_pins.hpp").read_text(encoding="utf-8"))


class PanelStopAndReachTests(unittest.TestCase):
    def test_the_panel_stop_comes_before_the_frames_already_received(self) -> None:
        link = source("main/link_server.cpp")
        loop = link.split("if (decoder.feed(rx[i], frame)) {", 1)[1].split("} while", 1)[0]
        self.assertIn("bungard::apply_panel_stop(g_stop_request, session);", loop)
        self.assertLess(loop.index("apply_panel_stop"), loop.index("session.on_frame"))
        self.assertIn("!g_stop_request.load() && eh3d::enqueue(d, n)", link)

    def test_the_link_brakes_each_address_on_its_own(self) -> None:
        link = source("main/link_server.cpp")
        self.assertIn("settings.brake = &g_brakes.of(peer, now_ms());", link)
        self.assertIn("settings.global_brake = &g_brakes.everybody();", link)
        self.assertIn("serve(fd, peer.sin_addr.s_addr);", link)

    def test_the_setup_code_stays_out_of_the_log_of_the_panel(self) -> None:
        reminder = source("main/app_main.cpp").split("void setup_reminder_task(void*) {", 1)[1].split("\n}", 1)[0]
        for call in re.findall(r"ESP_LOG\w\(.*?\);", reminder, re.S):
            self.assertNotIn("setup_code", call)
        self.assertIn("std::printf(", reminder)

    def test_the_setup_says_when_the_settings_were_not_saved(self) -> None:
        setup = source("main/web_server.cpp")
        self.assertIn('if (!store::save_settings(s)) return send_error(r, 500, "storage");', setup)
        self.assertLess(setup.index("if (!store::save_settings(s))"), setup.index("store::user_add(user, password, auth::Role::kAdmin)"))

    def test_the_rescue_access_point_is_watched_for_as_long_as_the_node_runs(self) -> None:
        network = source("main/network.cpp")
        task = network.split("void rescue_task(void*) {", 1)[1].split("\n}", 1)[0]
        self.assertIn("RescueWatch", task)
        self.assertIn("for (;;)", task)
        main = source("main/app_main.cpp")
        self.assertIn("if (!plan.ap.enabled) {", main)
        self.assertNotIn("network_ok && !plan.ap.enabled", main)

    def test_the_rescue_access_point_does_not_confirm_a_new_image(self) -> None:
        main = source("main/app_main.cpp")
        confirm = main.split("void confirm_firmware_task(void* argument) {", 1)[1].split("\n}", 1)[0]
        self.assertIn("image_is_reachable(link.has_ip, link.ap_active, link.ap_rescue)", confirm)
        self.assertIn("g_stop_input_failed", confirm)
        self.assertIn("g_status.ap_rescue = true;", source("main/network.cpp"))

    def test_both_ways_of_installing_take_the_same_largest_image(self) -> None:
        for name in ("main/web_server.cpp", "main/github_update.cpp"):
            self.assertIn("kMaxFirmware = ota::kSlotBytes;", source(name), name)
        self.assertIn("kSlotBytes = 0x300000;", source("core/ota_slot.hpp"))
        rows = re.findall(r"^ota_\d,\s*app,\s*ota_\d,\s*0x[0-9a-f]+,\s*(0x[0-9a-f]+)", (ROOT / "partitions.csv").read_text(encoding="utf-8"), re.M)
        self.assertEqual(rows, ["0x300000", "0x300000"])

    def test_a_panel_says_when_there_is_no_stop_input_and_when_the_settings_were_lost(self) -> None:
        api = source("main/machine_api.cpp")
        self.assertIn('.field("estop_off", ', api)
        self.assertIn('.field("settings_lost", store::settings_were_lost())', api)
        panel = source("panel/app.js")
        self.assertIn('note(t("stEstopOff"), "bad")', panel)
        self.assertIn('note(t("stSettingsLost"), "bad")', panel)
        init = source("main/node_store.cpp").split("void init() {", 1)[1].split("\n}", 1)[0]
        self.assertIn("write_blob(kLostKey", init)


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
