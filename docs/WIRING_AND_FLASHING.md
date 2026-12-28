# EH3D-NODE-BUNGARD: wiring and flashing guide

**English** · [Español](WIRING_AND_FLASHING_spa.md) · [Deutsch](WIRING_AND_FLASHING_deu.md) · [Français](WIRING_AND_FLASHING_fra.md) · [Italiano](WIRING_AND_FLASHING_ita.md) · [日本語](WIRING_AND_FLASHING_jpn.md) · [中文](WIRING_AND_FLASHING_zho.md) · [Português](WIRING_AND_FLASHING_por.md)

[User manual](USER_MANUAL.md)

> **Nothing described here has been tried on a board, a module or a machine.** Everything comes from the source code, its settings and the published files. Check every pin against the schematic of your board and with a meter, take the tool out and keep a hand on the mains switch. None of this is a safety system.

This node takes the place of the PC on the RS-232 port of the control unit of a Bungard CCD machine. Full wiring detail: [WIRING.md](WIRING.md).

## 1. What you need

- An ESP32-S3 board: **s3-eth** (Waveshare ESP32-S3-ETH, W5500, cable) or **s3-wifi** (ESP32-S3-WROOM-1 N16R8, Wi-Fi only). 16 MB flash and octal PSRAM. An image is for one board only.
- A USB data cable and a computer with Python.
- A MAX3232 RS-232 converter powered from 3.3 V and a straight DB9 cable (not null-modem).
- For the lamps five NPN transistors; for the spindle a PWM to 0-10 V converter and two relays or opto-couplers.

## 2. Board and power

Power the board by USB-C or its 5 V pin; the Ethernet board can also take PoE if it has the PoE part. Never PoE and 5 V at the same time.

A `p4-eth` profile (ESP32-P4) exists in the code; it is experimental and no image of it is published. The carrier board in [BOARD.md](BOARD.md) is a design on paper.

## 3. Wiring: inputs and outputs

The node is the DTE end of the cable. **An ESP32 pin is 3.3 V and RS-232 is about ±12 V: never connect them directly.** These are the factory pins of the S3 boards; all can be changed in the panel (page Machine).

| DB9 pin | Signal | GPIO | Through the MAX3232 |
|---|---|---|---|
| 3 | TXD | 17 | T1IN → T1OUT |
| 4 | DTR | 15 | T2IN → T2OUT |
| 1 | DCD | 16 | R1OUT ← R1IN |
| 9 | RI | 21 | R2OUT ← R2IN |
| 5 | GND | GND | GND |

| Signal | GPIO | Direction |
|---|---|---|
| HOME X / HOME Y / HOME Z | 1 / 2 / 7 | input |
| ENABLE / TOOL | 8 / 38 | input |
| Spindle speed PWM | 4 | output |
| FWD / REV | 5 / 6 | output |

- Pins 7 and 8 of the DB9 are tied inside the control unit; pins 2 and 6 are not used.
- Lamps: lamp anode → 10 kΩ → NPN base, emitter to ground, collector to the pin. A lit lamp pulls the pin low. Do not put an opto-coupler LED straight across a lamp.
- Spindle: PWM (2000 Hz) into the 0-10 V converter, its output to the drive's VI and ACM. FWD and REV close FOR and REV to DCM through a relay or opto-coupler, never directly; add a 10 kΩ resistor that keeps each one off while the chip starts.
- Join the grounds of the node, the converters and the machine. Set `spindle.max_rpm` to 0 if there is no spindle.
- Check the drive parameters in [WIRING.md](WIRING.md) against the manual of your drive before the first start: a wrong frequency can damage the spindle.

## 4. Physical stop

**The stop input is disabled from the factory** (`machine.estop.enabled` off, and no pin chosen on the S3 boards). Until you enable it the node reads no button, and the self-check reports `BND-E01` while the machine pins are on. To use it:

1. Wire a **normally closed (NC)** contact between a free GPIO and ground, through an opto-coupler or a protected input.
2. In the panel, page Machine, enable the emergency stop, choose the pin and leave *active low* off.
3. Save and restart. Pressed or cut wire = stop. Release the button and arm again from the program.

- With a normally open (NO) contact set `estop.active_low` on; a cut wire is then **not** detected.
- A wire shorted to ground is not detected.
- The button must also cut the spindle drive and the control unit **by itself**, with a second contact and no microcontroller. The node's input is never the only stop.

## 5. Flashing

The commands below use the `s3-eth` file. For the Wi-Fi board replace `s3-eth` with `s3-wifi`.

Download `eh3d-node-bungard-0.1.6-s3-eth-complete.bin` and `eh3d-node-bungard-0.1.6-s3-eth-complete.bin.sha256` into one folder from the [latest release](https://github.com/JuanenRac/EH3D-NODE-BUNGARD/releases/latest) (0.1.6 when this was written; use the newest names).

Check the download in PowerShell. The two values must be equal; if not, do not use the file.

```powershell
(Get-FileHash .\eh3d-node-bungard-0.1.6-s3-eth-complete.bin -Algorithm SHA256).Hash.ToLower()
Get-Content .\eh3d-node-bungard-0.1.6-s3-eth-complete.bin.sha256
```

Install esptool, connect the board with a USB data cable and find its port in Device Manager (`COM5` below is an example). If the port does not appear, hold BOOT, press RESET and release BOOT. `flash_id` must answer before you write anything.

```powershell
py -m pip install esptool
py -m esptool --chip esp32s3 -p COM5 flash_id
py -m esptool --chip esp32s3 -p COM5 write_flash 0x0 eh3d-node-bungard-0.1.6-s3-eth-complete.bin
```

The `-complete.bin` file goes to address `0x0` and **overwrites the stored settings and users**. The `-app.bin` file is only for the Firmware page of the panel, once the node runs.

The `.sig` files are the signatures that the firmware checks in its own updates; flashing by cable does not check them, so check the SHA-256.

### Images with no board mark, and recovery by cable

From the release after 0.2.0 on, the node refuses every firmware image that does not name its board (`wrong_firmware`): a file sent from the panel, a release from GitHub, an image sent by EH3D-SERVER and the start of the other slot. **The images already published (up to 0.2.0) carry no mark and are refused**, so a node with the new firmware cannot go back to them from the panel. A node that still runs an older firmware is updated to the new one as usual.

To put an older image back, or to recover a node that cannot be updated over the network, use the cable: write the `-complete.bin` of your board with the commands above (`write_flash 0x0`). The cable does not check the mark. It overwrites the stored settings and users, so export the settings first if the node still answers. Not tried on a board.

## 6. First start

The log and the set-up code come out on the **native USB port** of the chip (GPIO 19/20), 115200 baud, in any serial monitor. On a board with two USB sockets use the native one, not the USB-to-serial bridge.

1. Open the serial monitor and reset the board. While there is no user, the set-up code is printed every 15 seconds.
2. Join the Wi-Fi network `EH3D-SETUP-xxxxxx`; its password is the set-up code.
3. Open `http://192.168.4.1/`, enter the code and create the administrator.
4. Choose the way in (cable or the Wi-Fi to join) and the name of the node.
5. On the page Machine set the access token of the control link (8 to 64 printable characters). Without it the node refuses to be controlled.

Holding BOOT for 8 seconds within the first 30 seconds after power-up erases settings and users.

## 7. How to check it

- The serial log shows the name `EH3D-NODE-BUNGARD` and the version; the Firmware page of the panel shows the same version.
- Before connecting the machine: at the DB9, TXD idle must be negative.
- Page Status: the HOME lamps change when the axes are on their switches.
- With the stop enabled: press the button, then pull one of its wires; both must show a stop and arming must be refused.
- Read-only self-test from a computer, in a copy of the repository:

```powershell
python tools/selftest.py --host NODE --token TOKEN --user admin --password PASS
```

Adding `--active` turns the spindle and times the stops: only with the tool out. Follow [HARDWARE_CHECKLIST.md](HARDWARE_CHECKLIST.md); if a stop step fails, do not run a job.

## 8. What is not known

- The full pinout of the eurocard control unit and its interface card, beyond the DB9 signals and the lamp anodes named above.
- The frames of the Huanyang HY02D223B drive on RS-485: written from public descriptions and not confirmed. Keep `spindle.drive = analog`.
- Whether the pins above are free on the header of your board, and how much the box's 5 V supply can give.
