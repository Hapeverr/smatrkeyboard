# PC ESP32 Communication Port Separation

## Goal

Separate SmartKB's PC application communication path from the firmware debug
log path so the PC App can talk to ESP32-S3 over the native USB CDC interface
while developers monitor logs through a separate USB-TTL UART connection.

## What I Already Know

* The current concern is that COM20 is occupied by the serial monitor, so the
  PC App cannot open the same port for ESP32 communication.
* The hardware schematic in `docs/hardware/SCH_Schematic1_2026-06-15.pdf`
  shows the Type-C connector DP/DN nets connected to ESP32-S3 `IO20` and
  `IO19`, which is the native USB path.
* The schematic also shows ESP32-S3 `TXD0` and `RXD0`, which can be used as a
  separate UART debug path if exposed or wired to a USB-TTL adapter.
* The intended workflow is:
  * Type-C native USB: USB HID keyboard plus USB CDC protocol for PC App
    communication.
  * USB-TTL UART: ESP-IDF monitor and firmware logs only.
* Existing repo modules relevant to this task include `pc_app/`,
  `components/cdc/`, and app-layer CDC/CFG/AI command handling under
  `main/app/`.
* `pc_app/main.py` currently scans serial ports by Espressif VID/PID
  (`0x303A:0x4002`) and opens the first match.
* `main/app/cdc_app.c` currently has no dedicated handshake command; unknown
  commands return `ERR:unknown:<cmd>\n`.

## Requirements

* Document and support a two-port development workflow:
  * Type-C native USB remains the functional device port for HID and CDC.
  * UART0 via USB-TTL is used for debug monitor/log output.
* Prevent the PC App from depending on a hard-coded COM port such as COM20.
* Make the PC App identify the SmartKB CDC port reliably by scanning candidate
  serial ports and using a `PING` handshake.
* Keep a manual COM port override in the PC App configuration for debugging or
  unusual Windows enumeration cases.
* Prefer the manual port when configured; otherwise use automatic scan plus
  handshake.
* Avoid using the debug UART port for PC App protocol traffic.
* Keep existing firmware CDC protocol behavior compatible unless a protocol
  handshake extension is needed.

## Acceptance Criteria

* [ ] A developer can run `idf.py monitor` on the USB-TTL UART while the PC App
      connects to the Type-C USB CDC port.
* [ ] The PC App no longer requires a fixed COM20-style port setting for normal
      use.
* [ ] A manually configured COM port can override auto-detection for debugging.
* [ ] The PC App skips busy or non-SmartKB serial ports without crashing.
* [ ] The SmartKB CDC port can be detected by sending `PING\n` and receiving
      `PONG:SmartKB\n`.
* [ ] Firmware build passes after any firmware changes.
* [ ] PC App syntax/import smoke checks pass after any PC App changes.

## Definition of Done

* The task is implemented in the isolated worktree:
  `D:\a_colleage\smatrkeyboard-pc-esp32-comm`.
* Changes are committed on branch `fix-pc-esp32-communication`.
* `git diff --check` passes.
* `idf.py build` passes if firmware files are changed.
* PC App checks pass for changed Python files.
* Usage notes describe the Type-C plus USB-TTL wiring and port selection model.

## Technical Approach

Recommended MVP:

1. Inspect current PC App serial connection logic and CDC firmware command set.
2. Add a lightweight firmware CDC handshake command: `PING\n` returns
   `PONG:SmartKB\n`.
3. Update the PC App to enumerate serial ports, skip ports that are unavailable
   or fail the handshake, and select the first verified SmartKB CDC port.
4. Store an optional manual COM port override in the existing PC App JSON
   config. If set, try it first and require the same `PING` handshake before
   marking the device connected.
5. Add docs or in-app wording only where appropriate for the two-port debug
   workflow.

## Decision (ADR-lite)

**Context**: A single Windows COM port cannot be opened at the same time by
`idf.py monitor` and the PC App. The schematic confirms native USB and UART0
are separate hardware paths.

**Decision**: Use native USB CDC over Type-C for PC App protocol traffic, and
use UART0 through USB-TTL for debug logs/monitor. The PC App should identify
the correct CDC port by scanning candidate ports and sending `PING\n`; firmware
responds with `PONG:SmartKB\n`.

**Consequences**: Development needs two USB connections during debugging, but
the runtime communication path becomes reliable and no longer competes with
the log monitor.

## Expansion Sweep

### Future Evolution

* The handshake can later grow into `HELLO`/version discovery without changing
  the two-port hardware model.
* Manual port override can later be exposed in the WebUI if direct config-file
  editing is not friendly enough.

### Related Scenarios

* Reboot and WiFi config flows should continue using the same CDC port after
  reconnect.
* Prompt, clipboard, RGB, and AI commands should all share the verified CDC
  connection instead of opening their own serial handles.

### Failure / Edge Cases

* Candidate port is busy because `idf.py monitor` owns it: skip and keep
  scanning.
* Candidate port opens but does not respond to `PING`: close it and try the next
  candidate.
* Manual override points to the debug UART or a stale COM number: fail the
  handshake and report disconnected instead of treating it as SmartKB.

## Out of Scope

* Redesigning the USB composite HID/CDC descriptors unless required for port
  identification.
* Adding Bluetooth or WiFi-based PC communication.
* Changing OLED/font work currently being handled separately.
* Changing keyboard matrix, display rendering, pose, buzzer, or RGB behavior.
* Solving hardware exposure if UART0 pins are not physically accessible on a
  given assembled board.
* Adding a WebUI COM port picker in this MVP.

## Technical Notes

* Schematic source: `docs/hardware/SCH_Schematic1_2026-06-15.pdf`.
* Historical schematic screenshots under archived task
  `.trellis/tasks/archive/2026-06/06-15-minimal-keyboard-mvp/` confirm:
  * Type-C `DP` net connects to ESP32-S3 `IO20`.
  * Type-C `DN` net connects to ESP32-S3 `IO19`.
  * ESP32-S3 `TXD0` / `RXD0` are separate from the Type-C USB path.
* Current PC App candidate detection by VID/PID is useful but not sufficient
  when the machine has multiple Espressif serial devices or when the monitor
  owns one candidate port.
* A firmware-level handshake is the smallest reliable way for the PC App to
  distinguish SmartKB CDC from debug UART or unrelated ESP serial ports.
* Expected USB-TTL wiring:
  * USB-TTL RX -> ESP32-S3 TXD0
  * USB-TTL TX -> ESP32-S3 RXD0
  * USB-TTL GND -> ESP32-S3 GND

## Open Questions

* None for MVP.
