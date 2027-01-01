# The control link

A program on the network drives the machine through one TCP connection to the node (port 5800 by default). The connection itself is not encrypted: the token is proved, never sent, and every order is sealed (see below). The node holds no job and makes no decisions about motion: it checks who is asking, keeps a queue of bytes and sends them out of its UART at the line's own pace.

## Why the program sends bytes already spaced

The control unit of a Bungard CCD machine takes **one byte per motor step** at 38400 baud 8N1; the time between steps is made by the computer that drives it. A USB serial adapter delivers bytes in bursts once a millisecond, which makes the motors sound rough above about a thousand steps a second. Here the program places each step byte in a continuous stream, so that the position of the byte carries the time: a step byte is followed by filler bytes `0x00` (no axis bits, no motion) that make up the pause, and each byte takes 260.4 microseconds on the line. The node writes the stream to the UART in order and the UART spaces the bytes exactly. The Rust protocol library has `paced_stream()` for this.

A program may also send one byte per frame and keep the time itself (DRILLPRO does so for moves of Z alone): the node writes each one as soon as it is queued, so the time between two steps is the one at which the frames arrive. A network that holds frames back and then delivers them together puts those bytes on the line back to back.

## Frames

```
0xB5 | type | length (u16 LE) | payload | CRC-16/CCITT-FALSE (u16 LE)
```

The CRC covers the type, the length and the payload. The largest payload is 2048 bytes. A damaged frame is dropped and the decoder looks again from the byte after its false start.

| Type | Name | Direction | Payload |
|---|---|---|---|
| 0x01 | Hello | to node | the access token (text). Refused while a token is set (`PlainRefused`) unless `machine.link.allow_plain_token` is on: use HelloMac |
| 0x0A | HelloMac | to node | 32 bytes: HMAC-SHA256(token, `eh3d-bungard-hello` followed by the nonce of the Challenge). Must be the first frame; the token itself never travels |
| 0x0B | Sealed | to node | counter (u32, 1 for the first frame after HelloMac, then 2, 3...), the type and the payload of the frame it carries, and a tag of 16 bytes: the first half of HMAC-SHA256(K, counter, type and payload), where K = HMAC-SHA256(token, `eh3d-bungard-session` followed by the nonce). Every frame after a HelloMac comes this way |
| 0x02 | Arm | to node | none. The operator allows the machine to be moved |
| 0x03 | Disarm | to node | none. Empties the queue and releases the control unit's spindle (see below) |
| 0x04 | Dtr | to node | 1 byte: 0 = off, otherwise on |
| 0x05 | Write | to node | bytes for the control unit (only while armed) |
| 0x06 | Abort | to node | none. Empties the queue, sends `0xC0` (drivers off) and releases the control unit's spindle (see below), disarms |
| 0x07 | Ping | to node | none. Keeps an armed session alive |
| 0x09 | StopOnHome | to node | 1 byte: axes to watch (bit 0 X, 1 Y, 2 Z; 0 cancels). When one of their HOME lamps lights, the node empties its queue once and answers HomeSeen |
| 0x08 | Spindle | to node | speed in rpm (u16), optionally 1 byte direction (0 forward, 1 reverse; left out: the last one) and 1 byte of flags (bit 0: **at the end of the queue** - the command waits among the queued bytes and is applied when those before it have gone out). 0 rpm stops it |
| 0x81 | Info | to program | major, minor, patch (3 bytes), baud (u32), queue capacity (u32) |
| 0x82 | Status | to program | queue fill (u32), bytes sent (u32), armed (1), lines (1: CTS 1, DSR 2, RI 4, DCD 8), spindle rpm (u16), spindle direction (1), lamps (1: HOME X 1, HOME Y 2, HOME Z 4, ENABLE 8, TOOL 16), flags (1: bit 0 the node is finishing the job it holds, bit 1 the emergency-stop input is pressed, bit 2 the spindle drive does not answer or has not confirmed a stop) |
| 0x83 | Rx | to program | bytes the control unit sent |
| 0x85 | HomeSeen | to program | 1 byte: the lamps when a StopOnHome emptied the queue |
| 0x86 | Challenge | to program | 16 bytes: the nonce of this connection, new each time, sent as soon as the program connects |
| 0x84 | Error | to program | 1 byte: 1 not logged in, 2 bad token, 3 not armed, 4 queue full, 5 bad frame, 6 open control refused, 7 idle timeout, 8 no spindle output, 9 spindle must stop before reversing, 10 spindle stopped too recently to reverse, 11 the node is finishing the job it holds, 12 the token was sent in the clear and the node asks for the proof, 13 a sealed frame with a wrong tag or counter (the connection is closed), 14 a frame in the clear in a sealed session, 15 emergency stop (the stop input is pressed), 16 locked (the brake on wrong tokens holds the node), 17 update busy (a new image is being installed), 18 stopped from the panel (somebody pressed the stop button of the web panel: the machine is stopped and disarmed) |

Status is sent every 200 ms to a logged-in program.

## Rules that keep the machine from moving by accident

- **The token never travels.** The node sends a Challenge with a new nonce when a program connects; the program answers with HelloMac, the HMAC of that nonce with the token, and then seals every frame with the key of the session and a counter that goes up by one. Whoever listens to the network sees neither the token nor a frame he could send again: a sealed frame with a wrong tag, an old counter or a skipped one is refused and the connection is closed, and a frame in the clear is refused in a sealed session. The replies of the node are not sealed: they tell the state of the machine and move nothing. A Hello with the token in the clear is refused while a token is set, unless the setting `machine.link.allow_plain_token` is on (off by default), for a program that cannot give the proof yet.
- Nothing but Hello or HelloMac is accepted before a good greeting. A node with no token refuses control unless the setting `machine.link.allow_open` is on (a bench setting, off by default). The token, the port, the idle time and the queue are settings of the panel, not compiled into the image.
- A connection that does not send a good Hello within `machine.link.hello_timeout_ms` (five seconds by default, 1000 to 60000; there is no "no limit": a 0 in a settings file is read as five seconds) is closed, and so is one that sends `machine.link.max_bad_hellos` wrong Hellos (five by default; 0 = no limit), so a silent or guessing client cannot hold the only connection of the node for ever.
- Bytes for the control unit are accepted only while armed, and only if the whole frame fits in the queue (`QueueFull` otherwise: the program waits for the Status to show room).
- An armed session that sends nothing for `machine.link.idle_ms` (three seconds by default) is stopped, and so is one whose connection drops: the queue is emptied and `0xC0` (stepper drivers off) is sent. A lost cable cannot leave the machine running the rest of a move. Send Ping while a long move is queued and nothing else is being sent.
- **The control unit's own spindle** (not confirmed on a machine): a program may run it with bytes of the stream, and `0xC0` does not reach the latch that holds its run bit. The node keeps that latch as the bytes it has put on the line leave it (a byte with bit 7 set and bit 6 clear writes it; bit 4 is the run bit, bits 0-3 the speed level). When the run bit is set, every stop that sends `0xC0` sends after it the same latch with the run bit and the level cleared (`0x80`, or `0xA0` with the auxiliary output, which holds the chuck, left on), and Disarm sends that byte too. No brake is applied. A node that restarts does not know what the latch holds and sends no release at the start. A home stop leaves it as it is.
- The bytes that the UART task had already written into the transmit FIFO of the chip still go out after a stop: up to 128 bytes, about 33 ms at 38400 baud. The queue itself is emptied at once; the `0xC0` follows the FIFO. With the setting `machine.stop.drop_tx_fifo`, or a build with `EH3D_STOP_DROPS_TX_FIFO` (both off, not tried on a board), the node resets the FIFO first, so only the byte being shifted out goes before the `0xC0`; because the node then cannot know which of the last 128 bytes arrived, it sends the release of the spindle latch when any of them may have left the run bit set, with the auxiliary output on when any of them may have left it on.
- With the setting `machine.stop.safe_state_on_restart`, or a build with `EH3D_SAFE_STATE_ON_RESTART` (both off, not tried on a board), the node sends `0xC0` as soon as the line is up, and before a restart made by the firmware stops as above and sets the node's own spindle to 0. A crash or a watchdog reset runs only the part at the start.
- The spindle starts only while armed, never goes above the speed the node was built for (24000 rpm by default; a higher request is cut to it), and stops with the machine: Abort, Disarm, an idle timeout and a dropped link all set it to 0 rpm. It cannot change direction while it turns, nor until the spindle has been stopped for the settling time (3 s by default): stop it, wait, then ask for the other direction. The rules hold for what the output really does: a stop ordered now also drops the spindle commands still waiting in the queue, an immediate command cannot turn round a spindle that a queued command started, a queued start the other way after an immediate stop is refused until the settling time has passed, and so is any start the other way on a new connection while the output has been stopped for less than that.
- **Finishing the job it holds** (the setting `machine.link.finish_on_loss`, off by default): when an armed program goes quiet or drops, instead of stopping at once the node runs the bytes already in its queue to the end, with the spindle commands queued among them, and then switches the spindle and the drivers off. It takes nothing new while it does (every frame but Ping, Abort and Disarm answers `Draining`), gives up after `machine.link.max_drain_s` seconds whatever is left, and an Abort from a program that comes back, or the panel's stop button, ends it at once. The program cuts the job so that the end of what it queued is a safe place (Z up, between two holes) and puts the spindle's stop in the queue. The direction rules of the spindle apply to the queued commands too: no change of direction while the queued spindle turns, and the bytes between a queued stop and a start the other way (the pauses of the stream) must last as long as the settling time.
- The stop button of the panel stops and disarms; a logged-in program is answered with error 18, and the frames that had arrived behind the button are not obeyed.
- Wrong tokens are slowed down for each address on its own, so a guesser on one computer does not lock out the program on another. Behind that a count for every address together allows four times the free tries and never waits more than ten seconds.
- One program at a time.

The web panel (ports 80 and 443) shows the status and edits the settings but never moves the machine: moving it goes only through this link. While a program holds the machine armed the panel refuses to save settings (HTTP 409 `machine_armed`) and postpones a restart, because a write to flash could stall the stream; a search for Wi-Fi networks is refused too, because it would hold the panel (and its stop button) for seconds. The one exception: when a task that drives the machine hangs (control link, line writer, stop input or spindle drive) the node empties its queue, tells the drivers and the spindle off and restarts without waiting.

## What the node cannot see

The control unit does not report its limit switches on any serial line: it lights a lamp and stops the axis itself, and RI and DCD only follow DTR. A program homes an axis by sending more steps towards the switch than the travel is long, backing off a little and approaching again; the control unit swallows the surplus steps.
