# Claude Code Handoff - Minimal Keyboard Core

## Purpose

This file is the handoff marker for learning and reviewing the keyboard core
implemented by Codex. Start here, then read the referenced commits and files.

## Current State

Task: `.trellis/tasks/06-15-minimal-keyboard-mvp`

Status: code implemented, built successfully, awaiting hardware simulation and
physical row/column validation.

Key commits, newest first:

- `da057be` - fix keymap to match the confirmed arrow-only right side
- `4a4b66a` - document the minimal keyboard MVP task
- `b2c1716` - document the TinyUSB HID build contract
- `1cacce5` - implement the 6x17 keyboard-to-HID core

## Read Order

1. `.trellis/tasks/06-15-minimal-keyboard-mvp/prd.md`
2. `main/config.h`
3. `components/keyboard/include/keyboard_device.h`
4. `components/keyboard/keyboard_device.c`
5. `main/app/keymap.h`
6. `main/app/keyboard_app.c`
7. `main/app/hid_app.c`
8. `components/hid/tusb_config.h`
9. `components/hid/CMakeLists.txt`
10. `.trellis/spec/firmware/tinyusb-hid-conventions.md`

## Confirmed Hardware / Layout Facts

- Matrix size is 6 rows x 17 columns.
- Rows are `ROW0..ROW5`; columns are `COL0..COL16`.
- GPIO map lives in `main/config.h` and was read from the schematic PDF.
- The keymap uses `KC_NO` for empty or not-yet-designed positions.
- The right-side system/navigation keys previously inferred by Codex were
  removed. Only the arrow cluster is confirmed there:
  - `Up`: row 4, col 14
  - `Left`: row 5, col 14
  - `Down`: row 5, col 15
  - `Right`: row 5, col 16
- `Fn` is reserved in the keymap only. It has no layer behavior yet.

## Core Data Flow

```text
keyboard_scan()
  -> keyboard_get_events()
  -> task_keyboard()
  -> ctx->qhKeyboardHid
  -> task_hid()
  -> keymap_get()
  -> hid_keyboard_report()
  -> TinyUSB HID keyboard report
```

The device/app boundary is intentional:

- `components/keyboard/*` does GPIO matrix scanning only.
- `main/app/keyboard_app.c` owns the FreeRTOS task loop and queue send.
- `main/app/hid_app.c` owns queue receive, pressed-state tracking, and 6KRO
  report construction.
- `components/hid/*` owns TinyUSB device behavior.

## Important Learning Points

- The matrix scanner now uses `uint32_t` row bitmaps because 17 columns no
  longer fit in `uint16_t`.
- GPIO masks still require `1ULL << gpio` because ESP32-S3 GPIO numbers can be
  greater than 31.
- Matrix row bit operations use `1UL << col`, which is enough for 17 columns.
- HID output is standard Boot Keyboard 6KRO:
  - 1 modifier byte
  - 1 reserved byte handled by the HID device layer
  - 6 regular keycode slots
- More than six non-modifier keys pressed at once are currently truncated to
  the first six encountered in row/column scan order.
- Empty positions and `Fn` do not emit regular HID keycodes.

## Verification Already Run

`git diff --check` passed.

`idf.py build` passed and generated:

```text
build/smartkb.bin
```

The build command used from Codex was:

```powershell
$env:IDF_PATH='D:\ESP-IDF-V5.5.4\v5.5.4\esp-idf'
$env:IDF_TOOLS_PATH='C:\Espressif'
$env:IDF_PYTHON_ENV_PATH='C:\Espressif\tools\python\v5.5.4\venv'
$env:IDF_PYTHON_CHECK_CONSTRAINTS='0'
$env:PATH='C:\Espressif\tools\python\v5.5.4\venv\Scripts;C:\Espressif\tools\cmake\3.30.2\bin;C:\Espressif\tools\ninja\1.12.1;C:\Espressif\tools\xtensa-esp-elf\esp-14.2.0_20241119\xtensa-esp-elf\bin;C:\Espressif\tools\riscv32-esp-elf\esp-14.2.0_20241119\riscv32-esp-elf\bin;C:\Espressif\tools\esp32ulp-elf\2.38_20240113\esp32ulp-elf\bin;'+$env:PATH
C:\Espressif\tools\python\v5.5.4\venv\Scripts\python.exe D:\ESP-IDF-V5.5.4\v5.5.4\esp-idf\tools\idf.py build
```

Expected non-fatal environment warnings:

- ESP-IDF install directory `dubious ownership`
- component registry connection skipped if offline
- gdbinit generation warning

## Open Follow-Ups

- Validate the physical row/column-to-key mapping after hardware simulation.
- Adjust `main/app/keymap.h` if any switch coordinates differ from the layout
  image.
- Add `Fn` layer behavior only after the base matrix is confirmed.
- Do not add unconfirmed right-side system keys unless the user supplies a new
  layout showing those keys.
