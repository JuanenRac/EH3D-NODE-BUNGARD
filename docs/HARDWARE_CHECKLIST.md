# Hardware checklist - EH3D-NODE-BUNGARD

Run the automatic part first, then the steps by hand. Write the result next to each step (PASS / FAIL and what you saw) and keep the report file with the notes.

## Automatic part (the read-only run needs no machine)

```
python tools/selftest.py --host NODE --token TOKEN --user admin --password PASS
```

The token and the password can also come from `EH3D_TOKEN` and `EH3D_PASSWORD`; they are never printed. The report `selftest_bungard_<time>.txt` lands in the current folder. Without `--active` nothing is written to the node and nothing moves.

With the node wired to the machine, the spindle free to turn and the emergency stop in reach:

```
python tools/selftest.py --host NODE --token TOKEN --user admin --password PASS --active
```

It asks you to type `SI` before it arms the link, turns the spindle (1000 rpm for 2 s by default) and times three stops. The machine does not move on any axis. Every active test ends with the spindle stopped and the link disarmed, and the end of the run checks it again.

## By hand

| Step | What to do | What must happen | Result |
|---|---|---|---|
| 1 | Open the panel, change a setting | The Save bar is visible on every page and lights up only when something changed | |
| 2 | System page: export the settings, then import the same file | The forms show the same values; nothing is saved until you press Save | |
| 3 | Network page: add two backup Wi-Fi networks, Save, reload | Both are still listed; switch the main network off and the node joins a backup | |
| 4 | Generate a token, press the copy button | The token is on the clipboard, also over plain HTTP | |
| 5 | Start the spindle from the program, press the stop button of the panel | The spindle stops at once and the panel shows it stopped | |
| 6 | Start the spindle, press the hardware emergency stop | Spindle and drivers off; the node refuses to move until the stop is released | |
| 6a | With the stop input on and a normally closed (NC) button (factory, `estop.active_low` false): arm, start the spindle, then pull one wire of the button off the terminal (the cut wire) | The spindle and drivers go off at once, the panel shows the emergency stop and the node refuses to arm | |
| 6b | Leave that wire off and restart the node | It comes back stopped and stays stopped; with the wire back and the button released it can be armed again | |
| 6c | Only with a normally open (NO) button: set `estop.active_low` to true, restart, press it, then pull one wire off | The press stops the machine; the cut wire is NOT seen (a limit of an NO contact) | |
| 7 | Queue a move with a spindle start and a spindle stop inside the queue, then press Abort in the middle | The spindle stops, the queue is empty, the drivers are off | |
| 8 | Pull the network cable while the spindle turns | The spindle stops within the idle time (3 s by default) | |
| 9 | From the program send a homing command (`$H` in the GRBL-style G-code) | The axes search their switches and stop; the lamps show HOME | |
| 10 | Restart the node | It comes back disarmed with the spindle off | |
| 11 | Open the link from EH3D-DRILLPRO (or send the frames of `tests/testdata/frames.json`) and read Info, Status and a provoked Error (a Write before Arm) | The version, the baud rate and the queue size are the ones of the panel, Status arrives every 200 ms, and the Error code is the one of docs/PROTOCOL.md | |
| 12 | In the panel, signed in as administrator, change `estop.release_ms` and save; give a wrong password five times, then wait and give the right one. Then change the node's name only | The node asks for the password, refuses the wrong ones and after five makes you wait (the sign-in waits too); with the right one it saves. The name is saved with no question. No password appears in the log | |
| 13 | In the panel, create a user, set a password, make a viewer an administrator, change a lamp pin, the silence time (`idle_ms`) and switch `allow_open` on and off; then ask for a factory reset and cancel the box | Each asks for the password (switching off does not); a cancelled box changes nothing, and the node is not reset | |
| 14 | In the panel, signed in as administrator: export the settings, delete a test user, change the access token and change the Wi-Fi password; cancel the box once, then give the password. Then change only the node's name and the language; with no password typed, press the stop button | Each of the first four asks for the password and does nothing when the box is cancelled; the name and the language are saved with no question; the stop acts at once | |
| 15 | With `machine.stop.drop_tx_fifo` switched on in the panel and the node restarted (or a build with `EH3D_STOP_DROPS_TX_FIFO`): logic analyser on the TX line of the control unit, no machine connected. Arm, send a long run of filler bytes, press Abort; repeat 20 times. Then repeat with the control unit and the spindle connected, with a queued start of its spindle and Abort right after the program's own release byte | At most the byte being shifted out goes before `0xC0` (under 1 ms, not 33 ms); no broken byte on the line; the unit's spindle stops and the chuck stays as the program left it | |
| 16 | With `machine.stop.safe_state_on_restart` switched on in the panel and the node restarted (or a build with `EH3D_SAFE_STATE_ON_RESTART`): logic analyser on the TX line, no machine connected. Power the node on, then restart it from the panel (disarmed); repeat with a drive on the RS-485 line and the analyser on that line too | `0xC0` goes out once when the line is up, and again before the restart; the drive gets a stop frame before the node goes down and another after it starts | |

A FAIL on steps 5 to 8 (6a and 6b included) means: do not run a job on this node.
