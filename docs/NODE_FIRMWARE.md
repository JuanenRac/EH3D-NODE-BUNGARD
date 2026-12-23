# The firmware of the node

The firmware of an **ESP32-S3** node with two board profiles: `s3-eth`, the Waveshare ESP32-S3-ETH whose way in is the cable (W5500 Ethernet over SPI), and `s3-wifi`, an ESP32-S3-WROOM-1 N16R8 whose way in is Wi-Fi. An image is for ONE board. It turns the RS-232 port of the control unit of a Bungard CCD machine into a network port ([PROTOCOL.md](PROTOCOL.md)), reads the machine's lamps, drives a spindle through a 0-10 V speed signal and run/direction lines ([WIRING.md](WIRING.md)), and has a web panel for everything that differs from one node to another.

A third profile, `p4-eth` (the Waveshare ESP32-P4-ETH, an ESP32-P4 with the cable as its only way in), is experimental: the pin table of its chip (`core/board_p4_pins.hpp`, chosen by `core/board.hpp`), its board mark, its build target and its host tests exist, and the firmware code for its internal Ethernet MAC (`main/board_ethernet_p4.cpp`), for the random numbers and the network with no radio is written, but the image has never been built with ESP-IDF nor run on a board ([NOT_YET.md](NOT_YET.md)). The chip of a build comes from the board name (`s3-*` is the ESP32-S3, `p4-*` the ESP32-P4); the defaults are read in this order: `sdkconfig.defaults` (common), `sdkconfig.defaults.<chip>`, `sdkconfig.board.<board>`. The manual build workflow builds `s3-eth` and `s3-wifi` by default and `p4-eth` only when it is asked for by name.

**Nothing here has run on a board.** What has been done: the rules of the link, the settings and what every node shares are tested on a computer (nine suites), the messages the Rust library of EH3D-DRILLPRO speaks were exercised against a stand-in node, the panel was exercised against a stand-in node in a script (`tools/panel_mock.mjs`), and both images build with ESP-IDF 5.5.5 without warnings.

## What a node is

The generic part of this firmware (settings, network, panel server, users, update, log, self-protection) is the **firmware base** shared by the EH3D nodes: it lives in [EH3D-COMMON](https://github.com/JuanenRac/EH3D-COMMON) (`firmware_base/`) and a tool there keeps the copy in this project identical to it.

Everything that differs from node to node is **one settings document in flash**, edited from the node's own web panel, so the same image serves every node and no password, network or token is compiled in. The document has the settings every EH3D node has (identity, way in, access point, address, clock, panel mode, language, periodic restart) and a `machine` section of this node (the control link, the RS-232 pins, the lamps and the spindle). The code that reads, checks and writes it is `core/node_settings.hpp` and `core/node_config.hpp`: it touches no hardware, so all of it is tested on a computer.

## First start

A node with no user yet is in **set-up**:

1. It opens the Wi-Fi network `EH3D-SETUP-xxxxxx` (the last bytes of its MAC address), whose password is the set-up code, and repeats on its USB console every fifteen seconds how to continue. The code is made the first time the node starts and kept; it appears only on the USB console.
2. Join that network, open `http://192.168.4.1/` and enter the set-up code to create the administrator.
3. In the panel set the way in (Ethernet, or the Wi-Fi to join), the node's name and, in **Machine**, the access token of the control link. Without a token the node refuses to be controlled.

Holding the BOOT button for eight seconds in the first thirty after power-up erases the settings and the users: the node is back in set-up. A node that has no address after ninety seconds opens the set-up network again so that it cannot be left unreachable.

## The panel

HTTP on port 80 and HTTPS on port 443 (the node makes its own certificate the first time; the panel's mode `http`, `both` or `https` is a setting, `both` by default, and HTTP redirects to HTTPS when the mode is `https`). Eight languages: English, Spanish, German, French, Italian, Japanese, Chinese and European Portuguese, chosen by the browser and changeable. Two roles: **administrator** (everything) and **viewer** (reads). A wrong password is slowed down and a source address that keeps failing is blocked for a while.

The menu is on the left of a wide screen (the same layout as the panels of the ARMOR nodes) and on top of a narrow one, a phone, with the language, theme and sign-out next to it.

| Page | What it does |
|---|---|
| Status | Live: the link (program connected, logged in, armed), the queue and the bytes sent, the five lamps, the control unit's input lines, the spindle's speed and direction, and a warning while the node is finishing a job it holds. The only thing it does to the machine is the **stop button** (administrators): it empties the queue and switches the spindle and the drivers off, with or without a program connected |
| Machine | The `machine` settings in four cards: **Link** (port, access token, open control, idle time, queue, whether it finishes the job it holds when the program goes away, and for how long at most), **Control unit** (TX, RX, DTR, DCD, RI, CTS, DSR and whether the transceiver inverts the lines), **Lamps** (the five pins and their polarity) and **Spindle** (top speed, PWM pin and frequency, run forward / reverse pins, single direction line, polarity, settling time between directions). Wrong values are shown next to their field |
| Network | Ethernet or Wi-Fi (scan and join), fixed address or DHCP, the node's host name, the node's own access point |
| Users | Create, change and delete users and roles; change the own password |
| Firmware | The two slots and the version each holds; upload an image into the other slot; boot the other slot at the next restart (forward to the one just installed; the way back to an older or the same version, by upload or by switch, is refused with `not_newer` unless the bench setting that lets an unsigned image in is on). An empty slot or an image of another project is refused |
| Log | The node's log, with the memory report of every minute |
| System | Restart, factory reset (asks for the word RESET), periodic restart, time zone and NTP |

**While a program holds the machine armed, the panel refuses to save settings** (HTTP 409 `machine_armed`) and postpones a restart: a write to flash can stall the memory for a moment, and a move must not wait for it. Settings that the link reads at every connection (the token, open control, the idle time and the settling time between directions) apply as soon as they are saved; the rest (pins, port, queue, top speed) are taken when the node starts, and the panel says so and offers the restart.

The API of the panel is under `/api/v1/`; the part of this node is `GET` and `PUT /api/v1/machine` (the settings without the token, which is write-only: an empty token keeps the stored one and `token_clear` removes it) and `GET /api/v1/machine/status`. A token is 8 to 64 printable characters.

A change in the `machine` object of the stop input, the pins and their wiring, the spindle and its drive (`estop`, `pinout`, `uart`, `lamps`, `spindle`, `rs485`, `vfd` except `poll_ms`) or of the link's `idle_ms`, `max_drain_s`, `max_bad_hellos` and `brake_*`, or switching on `link.allow_open`, `link.allow_plain_token`, `link.finish_on_loss` or `update.allow_unsigned_upload`, sent to `PUT /api/v1/machine` or `PUT /api/v1/config`, also needs the member `password_again` with the password of the person signed in; the node checks it (`core/password_again.hpp`). Without it the answer is `403 password_again`, with a wrong one `403 wrong_password`, and under the limit of the sign-in `429 too_many_attempts` with `wait_s`. Nothing of the request is saved in those three cases. The settings sent over the USB console are not affected. The same member is needed by `POST /api/v1/users`, by `PUT /api/v1/users/{name}` with a new `password` or `role` `admin`, and by `POST /api/v1/factory-reset`; `PUT /api/v1/account` takes the current password in `current`, with the same limit. The member is also needed to change a network setting (`uplink`, `ip.*`, `ap.*`, `sta.*`, `node.id`, `node.hostname`, `web.*`, `link.port`) or the access token (`link.token`), by `POST /api/v1/config/export` (the export holds the secrets; it replaces the former `GET`) and by `DELETE /api/v1/users/{name}`. `POST /api/v1/machine/stop` never asks.

## Update and rollback

The firmware is replaced from the panel in three ways: by the **upload** of the `.bin`; by the **update from GitHub** (`main/github_update.cpp`: the node looks for the newest release of `JuanenRac/EH3D-NODE-BUNGARD`, `core/release_assets.hpp` picks the `<image>-<version>-<board>-app.bin` of its own board and refuses any address that is not a file of the repository's releases, the download is checked against the SHA-256 that the release publishes, against the signature of the key of the EH3D releases (`<image>.sig`, `core/release_sig.hpp`) and against the project name, the version inside and the one that runs, and an administrator asks for each step); and by **switching to the other slot**, which can first receive a **copy** of the running firmware. A release without the signature, or with a signature of another key or of other bytes, is refused before anything is set to boot: somebody who can change the files of a release on GitHub, without the private key, cannot make the node install his firmware. The upload of a `.bin` in the panel is not checked against the signature: it is the act of an administrator. In the three the image goes into the slot that is not running, the node checks it and boots it. A **new image is on probation**: it is confirmed once the panel is up and the node can be reached on some network for thirty seconds; if the panel cannot start, or no network is reachable within five minutes, the boot loader goes back to the previous image by itself. The image of the application (`...-app.bin`) is what the panel takes; the complete image (`...-complete.bin`: boot loader, partition table and application) is written with `esptool` at address 0 by cable.

## Memory and self-protection

The board has some 300 KB of internal memory, shared by the radio, the drivers and every task stack, and 8 MB of external RAM (PSRAM). TLS takes its memory from the external RAM and falls back to the internal one on a board without it; requests above 4096 bytes go to the external RAM first; the tasks that only read counters have their stack there. The minute line of the log gives the free internal memory, the least it has had and the biggest block.

A node that runs for months has to notice when it is in trouble and put it right without turning into a restart loop. The rules are pure functions in `core/node_guard.hpp` and `core/task_health.hpp` (tested on a computer) and `main/node_guard.cpp` acts: a guard looks every two seconds at the tasks the node registered as needed and at the internal memory, and after a minute of trouble logs it and restarts the node once, cleanly, at most three times an hour; **a gate at the door of the panel** refuses a new connection while the internal memory is under 28 KB; and a failed allocation is written in memory that survives a restart. The control link and the spindle are not touched by the gate, and a restart stops them as the link rules say (queue emptied, drivers and spindle off).

The guard also reads the **heartbeats** (a task that is in the list of FreeRTOS but whose loop no longer comes round is told as stalled after 30 seconds), a new image is **confirmed only when the subsystems the machine needs have started** (`core/node_guard.hpp`, `kSub*`), and an image **made for the other board** (`EH3D-BOARD-MARK:<board>` in the image, read back after `esp_ota_end` by `main/node_guard.cpp`) is refused with `wrong_firmware`. A crash leaves a **core dump** in the `coredump` partition; the log says so at the next start. All of it is tested on a computer except the reading of the flash and the dump itself, which need a board.

## Build

`tools/build_node.sh s3-eth` (or `s3-wifi`) writes `dist/eh3d-node-bungard-s3-eth.bin` in the ESP-IDF container (Linux or WSL with Docker, one build at a time). On Windows an installed ESP-IDF 5.5.5 builds the same, with `-D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.defaults.<chip>;sdkconfig.board.<board>"` (the chip is `esp32s3` for `s3-eth` and `s3-wifi`, `esp32p4` for `p4-eth`), and the images are `dist/eh3d-node-bungard-<version>-<board>-{app,complete}.bin` with their `.sha256`. The panel is packed into the firmware by `tools/pack_panel.py`. A cached `sdkconfig` keeps the old value of a line added to `sdkconfig.defaults`: delete `.compile/<board>` (or `build/<board>`) before building and run `python tools/check_sdkconfig.py` afterwards; it lists every line of `sdkconfig.defaults` that the build did not take.

The host tests (`build.bat` or `./build.sh`) build the core with any C++17 compiler and run ten suites (the update from GitHub: which file of a release is the image of a board, which addresses may be downloaded from and which versions are newer, is `test_release`): the link's frames and session rules, the settings and the `machine` section, what every node shares (retries, Improv Wi-Fi over serial, users and sessions, the network plan, JSON), the panel's texts in eight languages and the stacks of the tasks.

## Building in GitHub Actions

The release images are compiled by GitHub Actions, not on the maintainer's computer: start **Actions > Firmware build (manual)** (`.github/workflows/firmware-build.yml`, `workflow_dispatch` only, never on a push or a pull request). Only the owner of the repository can start it, and the commit must already be part of `main`.

- **Inputs:** `dry_run` (on by default: build and check only), `board` (empty = every `sdkconfig.board.<board>` file of the repository) and `ref` (`main` by default).
- **Raise the version in `eh3d.project.json` before the build.** The job looks for it inside every image and fails if it is not there. The same job fails if the sdkconfig of the build holds a secret; nothing secret is built into an image (the token, the network and the pins are settings of the node).
- **Container:** the official `espressif/idf:v5.5.5` image, pinned by its digest, with no cache of any kind. The build starts from a clean checkout, so no stale `sdkconfig` can get in.
- **Jobs:** `plan` (inputs, owner, commit in `main`), `build` (one job per board), `collect` (`SHA256SUMS`, `build-manifest.json` and a build-provenance attestation), `verify` (the artifact is checked as a stranger would check it), `draft` (only when `dry_run` is off: a draft release with the unsigned files, in its own job that waits for the approval of the owner in the `release` environment) and `notify`.
- **Files:** `<image>-<version>-<board>-app.bin` (the update from the panel) and `<image>-<version>-<board>-complete.bin` (flashed at address 0), in the artifact `firmware-<image>-<version>`. They are **not signed**: the signature is made on the maintainer's computer with the release key, which is never given to Actions.
- **When something fails:** the workflow writes the Job Summary and opens (or updates) an issue labelled `build-failed` that names the job, the step, the reason and the link of the run; a later good build closes it.
- **A build that never ends:** `build-watchdog.yml` runs every hour and opens an issue `build-stuck` (with the link and how to cancel it) when a run has been queued or running for more than `max_minutes` of `.github/build-watchdog.json` (120). It closes the issue when none is stuck; a scheduled workflow stops after 60 days without activity in the repository, so start it by hand once if it did.

The local build (`build.bat`, `build.sh` and the compiler script of the maintainer) stays for development and for flashing a board by cable.

## What is not done

- The node's **finishing of the job it holds** has not run on a board; its rules (the state machine, the queued spindle commands and their direction rules) are tested on a computer.
- A **physical stop input** (the carrier board has a place for a push-button).
- The **signature of the releases**: checked by the update from GitHub against the key of the EH3D releases and tested on a computer with a signature made by `ssh-keygen`; the update from GitHub itself has not run on a board against the real GitHub, and the upload in the panel is not checked against it.
- The panel has been looked at in a real browser (Edge, against the stand-in node `tools/panel_mock.mjs`, which serves it without a board), not on a board.
- Everything on a **real board**: the first flash, the first set-up, the link against the Rust library and a machine.
