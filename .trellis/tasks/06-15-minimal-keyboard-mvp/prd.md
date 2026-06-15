# Minimal Keyboard Core

## Goal

Build the keyboard core firmware path for the 6x17 hardware matrix: scan the matrix, translate physical keys through a keymap, and emit USB HID keyboard reports to a host computer.

## What I Already Know

* The user has a mostly drafted hardware schematic and wants to continue the project toward a minimal keyboard.
* The schematic shows the keyboard matrix is actually 6 rows x 17 columns, not the earlier 6x16 assumption.
* The user initially chose a single-key validation MVP, then expanded scope to building the keyboard core before hardware simulation is finished.
* The user provided `C:\Users\lenovo\Desktop\SCH_Schematic1_2026-06-15.pdf`; it has 2 pages.
* Page 1 shows the ESP32-S3 control schematic and peripheral connections.
* Page 2 shows the switch/RGB matrix schematic.
* The user provided a keyboard matrix layout image with rows 0-5 and columns 0-16.
* The user provided a keyboard-layout-editor image for the intended logical layout.
* User layout intent:
  * The middle four rows should match a conventional keyboard layout.
  * Top row starts with `Esc`, then `F1` through `F12`.
  * Bottom row from left to right is `Ctrl`, `Win`, `Alt`, `Space`, `Alt`, `Win`, `Fn`, `Ctrl`.
  * Only the arrow cluster is confirmed in the rightmost columns; no other
    right-side navigation/system keys are designed yet.
* The repository already has device-layer keyboard matrix scanning in `components/keyboard/keyboard_device.c`.
* The repository already has device-layer TinyUSB HID report sending in `components/hid/hid_device.c`.
* `main/app/keyboard_app.c` and `main/app/hid_app.c` are currently stubs.
* `main/task_table.c` already defines a `qhKeyboardHid` queue carrying `keyboard_event_t` from the keyboard task to the HID task.
* Project specs require device/app separation: hardware operations stay in `components/`, FreeRTOS loops and queue communication stay in `main/app/`.

## Hardware Facts From Current Schematic

Matrix dimensions:

* Rows: `ROW0` through `ROW5`
* Columns: `COL0` through `COL16`
* Logical size: 6 x 17
* Physical layout has empty positions; the keymap must support `KC_NO`/0 entries for absent keys.

GPIO mapping read from schematic page 1:

| Signal | ESP32-S3 GPIO |
| --- | --- |
| ROW0 | GPIO1 |
| ROW1 | GPIO2 |
| ROW2 | GPIO3 |
| ROW3 | GPIO4 |
| ROW4 | GPIO5 |
| ROW5 | GPIO6 |
| COL0 | GPIO11 |
| COL1 | GPIO12 |
| COL2 | GPIO13 |
| COL3 | GPIO14 |
| COL4 | GPIO15 |
| COL5 | GPIO16 |
| COL6 | GPIO17 |
| COL7 | GPIO18 |
| COL8 | GPIO21 |
| COL9 | GPIO35 |
| COL10 | GPIO36 |
| COL11 | GPIO37 |
| COL12 | GPIO38 |
| COL13 | GPIO39 |
| COL14 | GPIO40 |
| COL15 | GPIO41 |
| COL16 | GPIO42 |

Other relevant signals:

| Signal | ESP32-S3 GPIO |
| --- | --- |
| USB DN | GPIO19 |
| USB DP | GPIO20 |
| SCL_S3 | GPIO9 |
| SDA_S3 | GPIO8 |
| BUZZER | GPIO10 |
| RGB | GPIO47 |
| INT | GPIO45 |
| BOOT | GPIO0 |

## Recommendation

The next step should be a minimal vertical slice, not more isolated driver polishing.

Recommended order:

1. Update the matrix dimensions and pin map in `main/config.h` from 6x16 to 6x17.
2. Update the keyboard scan bitmap from 16-bit rows to at least 32-bit rows because 17 columns no longer fit in `uint16_t`.
3. Implement a full 6x17 keymap table with empty positions represented as `0`.
4. Implement the keyboard app task: scan every `KEYBOARD_SCAN_MS`, collect events, and send them to `ctx->qhKeyboardHid`.
5. Implement the HID app task: consume key events, maintain current pressed-key state, translate row/col through the keymap, and call `hid_keyboard_report()`.
6. Keep HID output to standard boot keyboard 6KRO for the first core version.

## Requirements (Evolving)

* Keep device-layer APIs focused on hardware operations.
* Keep app-to-app communication through FreeRTOS queues.
* Build a keyboard-to-HID path using the existing `keyboard_scan()`, `keyboard_get_events()`, `qhKeyboardHid`, and `hid_keyboard_report()` APIs.
* Use `main/config.h` as the single source of truth for hardware dimensions and pins.
* Change the keyboard matrix model from 6x16 to 6x17.
* Implement a complete 6x17 keymap table, including empty positions.
* Use standard HID boot keyboard reports with 6 regular key slots plus modifiers.
* Support key press and key release events.
* Ignore unmapped/empty matrix positions.
* First keymap should follow the user-provided conventional layout:
  * Row 0: `Esc`, `F1`-`F12`, with unused physical positions mapped to `KC_NO`.
  * Rows 1-4: conventional number/QWERTY/shift rows.
  * Row 5: `Ctrl`, `GUI`, `Alt`, `Space`, `Alt`, `GUI`, `Fn`, `Ctrl`.
  * Rightmost columns: only `Up`, `Left`, `Down`, and `Right` are mapped; all
    other undesigned positions are `KC_NO`.
* `Fn` is reserved in the keymap but does not need layer behavior in the first implementation.

## Acceptance Criteria (Evolving)

* [ ] Pressing a mapped matrix position sends the expected HID key to the host.
* [ ] Releasing a mapped matrix position sends an empty/updated HID report so the host sees key-up.
* [ ] The firmware treats the keyboard matrix as 6 rows x 17 columns.
* [ ] The keyboard scanner handles 17 columns without bitmap truncation.
* [ ] Empty physical positions do not emit HID keycodes.
* [ ] `idf.py build` passes with zero errors.
* [ ] The implementation preserves device/app separation.

## Open Questions

* None blocking. Physical row/col-to-logical-key placement will be encoded from the supplied matrix/layout images and can be adjusted after hardware testing.

## Out of Scope (Temporary)

* Layers, combos, macros, remapping UI, NKRO, RGB, display integration, wireless behavior.
* Advanced debounce beyond the existing scan-interval strategy unless hardware testing proves it necessary.

## Technical Notes

* Relevant specs read: `.trellis/spec/backend/directory-structure.md`, `.trellis/spec/backend/quality-guidelines.md`, `.trellis/spec/firmware/index.md`.
* Relevant code inspected: `components/keyboard/keyboard_device.c`, `components/keyboard/include/keyboard_device.h`, `components/hid/hid_device.c`, `components/hid/include/hid_device.h`, `main/app/keyboard_app.c`, `main/app/hid_app.c`, `main/config.h`, `main/task_table.c`, `main/bsp_system.h`.
* Existing handoff note also recommends connecting `keyboard_scan() -> keyboard_get_events() -> qhKeyboardHid -> hid_keyboard_report()` as the next optimization.
* Schematic image supplied by the user shows labels ROW0, ROW1, ROW2, ROW3, ROW4, ROW5 and COL0 through COL16 on the ESP32-S3 section.
* PDF pages were rendered into task-local reference images:
  * `.trellis/tasks/06-15-minimal-keyboard-mvp/schematic-page1.png`
  * `.trellis/tasks/06-15-minimal-keyboard-mvp/schematic-page2.png`
