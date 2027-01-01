# EH3D-NODE-BUNGARD: user manual

**English** · [Español](USER_MANUAL_spa.md) · [Deutsch](USER_MANUAL_deu.md) · [Français](USER_MANUAL_fra.md) · [Italiano](USER_MANUAL_ita.md) · [日本語](USER_MANUAL_jpn.md) · [中文](USER_MANUAL_zho.md) · [Português](USER_MANUAL_por.md)

**[Wiring and flashing guide](WIRING_AND_FLASHING.md)**

Firmware for an ESP32-S3 that takes the place of the PC on the RS-232 port of the control unit of a Bungard CCD drill and router. A program connects over TCP with a token, arms the machine and sends the bytes of a move; the node queues them and sends them at the pace of the line (38400 baud 8N1). It also reads the machine lamps, drives a spindle and serves a web panel. It does not plan moves and holds no job of its own.

Status: the rules are tested on a computer and the images build. **It has never been flashed or run on a board, nor connected to a machine.**

## Wiring

**All pins and connections below are the ones the code defines. None has been checked on a real board: treat every one as unconfirmed and verify it against the schematic of your board and with a meter.**

The node is the DTE end of a straight DB9 cable (not null-modem). **An ESP32 pin is 3.3 V and RS-232 is about ±12 V: never connect them directly.** Use a MAX3232 converter powered from 3.3 V. Pins 7 and 8 are tied inside the control unit; pins 2 and 6 are not wired.

| DB9 | Signal | GPIO |
|---|---|---|
| 3 | TXD | 17 |
| 4 | DTR | 15 |
| 1 | DCD | 16 |
| 9 | RI | 21 |
| 5 | GND | GND |

| Signal | GPIO | Meaning |
|---|---|---|
| HOME X / Y / Z | 1 / 2 / 7 | Axis on its limit switch. |
| ENABLE / TOOL | 8 / 38 | Machine active; tool (never seen lit). |
| Spindle PWM | 4 | 2000 Hz PWM into a PWM to 0-10 V converter. |
| Run FWD / REV | 5 / 6 | Run forward and reverse, never both on. |
| E-stop | — | No pin by default on the S3 boards; choose one in the settings. |
| RS-485 TX/RX/DE | — | Only for `spindle.drive = modbus`; no pins by default on the S3 boards. |

- Read each lamp through a transistor buffer (10 k into the base of an NPN, collector to the pin): a lit lamp pulls the pin low. Do not put an opto-coupler LED straight across a lamp.
- Never wire a pin straight to the input of a spindle drive: use a transistor, opto-coupler or relay, with a resistor that holds it off while the chip resets. Share ground with the converter and the drive.
- The stop button should have two contacts: one cuts the spindle run line and the enable line without any microcontroller (a carrier board that is only a design), the other goes to the node as a normally closed loop to ground from a protected input.
- Boards: `s3-eth` (Waveshare ESP32-S3-ETH, W5500 on GPIO 9-14), `s3-wifi` (ESP32-S3-WROOM-1 N16R8). `p4-eth` is experimental, has another pin table and its machine outputs stay off until `pinout.enabled` is turned on.

## First setup

1. Get the image of your board (`s3-eth` or `s3-wifi`) from the release or build it with ESP-IDF 5.5.5. `-complete.bin` is written at address 0 by cable; `-app.bin` is the one the panel takes. No image has been flashed to a board yet.
2. On the page Machine set the access token of the control link (8 to 64 printable characters). Without it the node refuses to be controlled.
3. A node with no user opens the Wi-Fi network `EH3D-SETUP-xxxxxx`. Its password is the set-up code, shown only on the USB console (repeated every 15 s).
4. Join it, open `http://192.168.4.1/`, enter the code and create the administrator.
5. Set the way in (cable or the Wi-Fi to join) and the name of the node.

Holding BOOT for 8 s within the first 30 s after power-up erases settings and users.

## Web panel

HTTP on port 80 and HTTPS on 443 with a certificate the node makes for itself (mode `http`, `both` or `https`; `both` by default). Eight languages. Roles: administrator (everything) and viewer (reads). Wrong passwords are slowed down, and requests from outside the allowed networks (`admin_sources`) are refused.

| Page | Meaning |
|---|---|
| Status | Link, queue, lamps, input lines, spindle; the only action on the machine is the **stop button** (anyone signed in). The page warns when the stop input is pressed and when the spindle drive does not answer. |
| Machine | Four cards: Link, Control unit, Lamps, Spindle. Pins, port and queue take effect after a restart. |
| Network | Ethernet or Wi-Fi, DHCP or fixed address, host name, access point, backup networks. |
| Users | Create, change and delete users and roles; change your own password (8 to 64 characters). |
| Firmware | The two firmware slots; upload an image, install from the GitHub release, switch or copy a slot. |
| Log | The log of the node. |
| System | Restart, factory reset, periodic restart, time zone and NTP, export and import of settings (the export holds secrets: keep it private). |
| Help | A help topic for each page. |

**Some things ask for the password again.** An open session alone is not enough for: creating a user, changing any password (your own too), making somebody an administrator, resetting the node to factory settings, or changing the stop input (`estop.*`), what a stop and a restart send (`stop.*`), the pins and their wiring (`pinout.enabled`, `uart.*`, `lamps.*`, `spindle.*`, `rs485.*`, `vfd.*` except `poll_ms`), the silence, draining and token-brake limits of the link (`idle_ms`, `max_drain_s`, `max_bad_hellos`, `brake_*`), or switching on `link.allow_open`, `link.allow_plain_token`, `link.finish_on_loss` or `update.allow_unsigned_upload`. The node asks for the password of the person signed in and checks it itself (`password_again` in the body of the request; `current` when you change your own password). Wrong passwords count against the same limit as the sign-in, and the password is never stored or logged. It also asks to export the settings (the file holds the secrets; `POST /api/v1/config/export`), to delete a user, to change the access token (`link.token`) and to change a network setting (`uplink`, `ip.*`, `ap.*`, `sta.*`, `node.id`, `node.hostname`, `web.*`, `link.port`). Stopping the machine never asks. Every other setting is saved as before, and so is taking a right away. It is also asked to switch on `update.server_enabled` and to change `update.server_key`.

## Interfaces

Control link: one TCP connection, port 5800, frames `0xB5 | type | length | payload | CRC-16`. The connection is not encrypted; the token is proved by HMAC and never sent, and each frame is sealed with a counter. One program at a time.

| Frame | Meaning |
|---|---|
| `0x0A HelloMac` | Log in: HMAC-SHA256 of the nonce of the Challenge. |
| `0x0B Sealed` | Every later frame, with counter and tag. |
| `0x02 Arm / 0x03 Disarm` | Allow or stop allowing moves; Disarm empties the queue. |
| `0x05 Write` | Bytes for the control unit, only while armed. |
| `0x06 Abort` | Empty the queue, drivers off, spindle off, disarm. |
| `0x07 Ping` | Keeps an armed session alive. |
| `0x08 Spindle` | Speed and direction, optionally at the end of the queue. |
| `0x09 StopOnHome` | Drop the queue when a HOME lamp of the chosen axes lights. |
| `0x81-0x86` | Info, Status (every 200 ms), Rx, Error, HomeSeen, Challenge. Details in PROTOCOL.md. |

Panel API (needs a signed-in user). It never moves the machine; `machine/stop` only stops it.

```text
GET  /api/v1/session status wifi/scan config machine machine/status machine/pins users log ota/progress ota/copy ota/check
POST /api/v1/setup login logout users config/export reboot factory-reset time machine/stop ota ota/signature ota/switch ota/copy ota/install ota/check
PUT  /api/v1/config machine account users/{name}
DELETE /api/v1/users/{name}
```

**Update sent by EH3D-SERVER** (off from the factory): `GET /api/v1/server-update` and `POST /api/v1/server-update/image`, with no sign-in. Each request carries a proof made with the key of this node and a single-use nonce. The image is installed only with the signature of the releases, for this board and newer, and it is refused while the machine is armed. In `https` mode these two routes answer over HTTPS only: register the node in EH3D-SERVER with the scheme `https` and confirm the fingerprint of its certificate. Tested on a computer only.

## Settings

Edited on the panel and kept in flash. The keys are under `machine.`.

| Key | Default | Meaning |
|---|---|---|
| `stop.drop_tx_fifo` | `off` | A stop empties the transmit FIFO before `0xC0` (not tried on a board; asks for the password; taken at restart). |
| `stop.safe_state_on_restart` | `off` | `0xC0` when the node starts and before it restarts (not tried on a board; asks for the password; taken at restart). |
| `link.port` | `5800` | TCP port of the control link. |
| `link.token` | — | Access token, write-only. |
| `link.allow_open` | `off` | Accept control with no token (bench only). |
| `link.allow_plain_token` | `off` | Also accept the token in the clear. |
| `link.idle_ms` | `3000` | An armed session silent this long is stopped. |
| `link.hello_timeout_ms` | `5000` | A connection with no good Hello is closed. |
| `link.max_bad_hellos` | `5` | Wrong Hellos before closing (0: no limit). |
| `link.queue_bytes` | `262144` | Bytes the node can hold. |
| `link.finish_on_loss` | `off` | When the program goes away, finish the queued job instead of stopping. |
| `link.max_drain_s` | `600` | Longest time it may finish alone, s. |
| `uart.rs232_inverted` | `on` | The converter inverts the control lines. |
| `lamps.active_low` | `on` | A lit lamp pulls the pin low. |
| `spindle.max_rpm` | `24000` | Speed at full signal; 0: no spindle. |
| `spindle.reverse_delay_ms` | `3000` | Stopped time before the direction may change. |
| `spindle.dir_single` | `off` | One run line and one direction line. |
| `spindle.drive` | `analog` | `analog` or `modbus` (frames unconfirmed). |
| `estop.enabled` | `off` | Read the physical stop input. |
| `pinout.enabled` | `on (s3) / off (p4)` | Master switch of the machine pins. |
| `selfcheck.enabled` | `on` | Self-check of the node. |
| `update.allow_unsigned_upload` | `off` | Accept an unsigned uploaded image (bench only). |
| `update.server_enabled` | `off` | Accept an update sent by EH3D-SERVER (asks for the password to switch on). |
| `update.server_key` | - | Key EH3D-SERVER made for this node, 64 hex characters; write-only. |

## Safety and stop behaviour

- Nothing is accepted before a good login, and bytes only while armed.
- A silent or dropped armed session (3 s) empties the queue, sends `0xC0` (drivers off) and sets the spindle to 0, unless `finish_on_loss` is on.
- Up to 128 bytes already in the transmit FIFO (about 33 ms) still go out after a stop, unless `stop.drop_tx_fifo` (or the build option `EH3D_STOP_DROPS_TX_FIFO`) is on.
- With `estop.enabled`, a press or a broken wire stops spindle, queue and drivers and blocks arming until released. It is off by default.
- The spindle starts only while armed, is limited to `max_rpm` and never reverses while turning. No brake is applied.
- The control unit's own spindle latch is released on every stop after it was run; a node that restarted does not know its state (unconfirmed on a machine).
- The node sees no limit switches except as lamps; homing relies on the control unit stopping the axis.
- **This is not a safety system.** The stop that protects people must cut the machine by itself, without firmware.

## Error codes

Error frame (0x84) of the control link:

| Code | Meaning |
|---|---|
| 1 | Not logged in. |
| 2 | Bad token. |
| 3 | Not armed. |
| 4 | Queue full: wait for room. |
| 5 | Bad frame. |
| 6 | Open control refused. |
| 7 | Idle timeout. |
| 8 | No spindle output. |
| 9 | Stop the spindle before reversing. |
| 10 | Spindle stopped too recently to reverse. |
| 11 | The node is finishing its job. |
| 12 | Token sent in the clear; send the proof. |
| 13 | Sealed frame with wrong tag or counter; connection closed. |
| 14 | Clear frame in a sealed session. |
| 15 | Emergency stop pressed. |
| 16 | Locked by the brake on wrong tokens. |
| 17 | An image is being installed. |
| 18 | Somebody pressed the stop button of the panel: the machine was stopped and disarmed. |

Self-check codes (in `selfcheck_codes`; the verdict is `ok`, `warn` or `fail`):

| Code | Severity | Meaning |
|---|---|---|
| `BND-N01` | warn | Network is not up. |
| `BND-S01` | warn | No token and open control off: control refused. |
| `BND-S02` | warn | Open control on: anyone on the network can drive. |
| `BND-S03` | info | Finishes the job when the program leaves. |
| `BND-S04` | warn | Idle time longer than the limit. |
| `BND-Q01` | warn | Queue almost full. |
| `BND-P01` | fail | Spindle above top speed. |
| `BND-P02` | info | No spindle output. |
| `BND-D01` | info | Finishing the job it holds. |
| `BND-C01` | info | Machine pins are off. |
| `BND-C02` | warn | RS-485 drive frames not confirmed. |
| `BND-C03` | fail | Spindle drive does not answer: not known to be stopped. |
| `BND-E01` | warn | Pins on but the physical stop input off. |
| `BND-U01` | warn | Unsigned uploads accepted (bench setting). |

Refusals of the web panel:

| Code | Meaning |
|---|---|
| `403 outside_network` | The request comes from a network that is not allowed. |
| `403 forbidden` | Your role may not do this. |
| `429 too_many_attempts` | Too many wrong passwords; wait `wait_s` seconds. |
| `403 password_again` | This action needs the password again. |
| `403 wrong_password` | The password given again is wrong. |
| `invalid` | Some setting is wrong; `problems` names each field. |
| `422 would_lock_out` | The new list of allowed networks would shut you out. |
| `409 not_newer` | The image is not newer than the running one. |
| `wrong_firmware` | The image is for another board, or it names no board (an older image). |
| `409 machine_armed` | A program holds the machine armed: settings are not saved and a restart waits. |

## Troubleshooting

| Symptom | What to check or do |
|---|---|
| The set-up code is unknown. | Read the USB console; it is printed every 15 s. |
| The node cannot be reached. | After 90 s with no address it opens the set-up network again. Check cable or Wi-Fi. |
| The program is refused. | Token set? Another program connected? See the error code above. |
| Settings will not save. | Disarm the program first (409 `machine_armed`). |
| The control unit ignores the node. | Check the converter, DTR and DCD, `rs232_inverted`, and that the cable is straight. TXD idle must be negative at the DB9. |
| The spindle does not start. | Armed? `max_rpm` above 0? Converter supply, common ground, drive set to external control. |
| A new image reverts by itself. | It is confirmed only when the panel is up and a network is reachable; otherwise the boot loader goes back. |

## Limits

- One machine, one spindle, one program at a time.
- The link and the plain HTTP panel are for a trusted workshop network, not the Internet.
- Limit switches are seen only as lamps.
- The RS-485 frames for the Huanyang HY02D223B drive come from public descriptions and are not confirmed.
- The panel upload checks signature and version; a wrong drive frequency set by hand can damage a 400 Hz spindle.
- Wi-Fi is not available on the ESP32-P4.

## Not tried on hardware

Everything that needs hardware:

- Flashing, first set-up and the web panel on a board.
- The link with a real control unit and any axis move.
- Lamps, spindle (analog or RS-485), emergency stop input and finishing a job on loss.
- Update from GitHub, rollback and the `p4-eth` image.

Before the first move follow HARDWARE_CHECKLIST.md, with the tool removed and a hand near the power switch.
