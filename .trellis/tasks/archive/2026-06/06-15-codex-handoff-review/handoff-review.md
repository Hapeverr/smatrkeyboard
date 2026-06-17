# SmartKB Codex Handoff Review

## Scope

This review is based on repository files inspected during the Codex handoff task. The note that earlier work was done through DeepSeek + Claude Code comes from the user conversation, not from repository metadata. The quality assessment below evaluates the code artifacts in this repo, not the tools themselves.

## Current Architecture

SmartKB is an ESP-IDF single-repo firmware project with a clear device/app split:

* `components/<module>/` holds device-layer code such as keyboard scanning, HID USB descriptors, WiFi init, buzzer PWM init, and scheduler infrastructure.
* `main/app/` holds FreeRTOS task functions. Most app tasks are still stubs with TODO comments.
* `main/task_table.c` declares task and queue configuration tables.
* `components/scheduler/` creates FreeRTOS queues, calls device init functions, and creates tasks from the declaration tables.
* `main/config.h` is the single shared location for hardware constants, queue context fields, and queue IDs.

This matches the repo spec in `.trellis/spec/backend/directory-structure.md` and `.trellis/spec/backend/quality-guidelines.md`.

## What Is Good

* The main architectural boundary is sound: device code does hardware work, app code owns FreeRTOS task loops, and `main.c` stays small.
* The scheduler/table approach is a good embedded adaptation of a bare-metal scheduler table. It centralizes task and queue registration and keeps `main.c` from becoming a manual init list.
* `components/keyboard/keyboard_device.c` has a coherent 6x16 matrix scanning implementation using bitmap state and XOR change detection.
* `components/hid/` is unusually well documented for a learning-stage firmware project. The TinyUSB descriptor code is readable and the important HID conventions were captured into `.trellis/spec/firmware/tinyusb-hid-conventions.md`.
* CMake structure mostly follows ESP-IDF component conventions, including `target_include_directories(... ${CMAKE_SOURCE_DIR}/main)` so device components can read `config.h`.

## Main Risks

* ~~The product main path is not connected yet.~~ **Updated 2026-06-17**: keyboard→HID main path is now connected (Session 10–11). `task_keyboard()` calls `keyboard_scan()` → `keyboard_get_events()` → `xQueueSend(qhKeyboardHid)`, and `task_hid()` dequeues via `xQueueReceive(qhKeyboardHid)` → `hid_keyboard_report()`. Awaiting hardware verification.
* Queue mapping had an avoidable footgun: adding a queue requires synchronized edits in `config.h`, `task_table.c`, and `scheduler.c`. Before this task, missing a `queueSlots[]` entry could compile but fail later.
* `keyboard_scan()` stores at most 16 changed events per scan. That may be acceptable for MVP, but it should be called out when implementing full keyboard behavior.
* Display and pose both create an I2C master bus in their own device init functions. That may conflict once both modules are enabled against the same `I2C0_PORT`; it deserves a later shared I2C bus design task.
* Several app tasks are currently scaffolding only. That is fine for staged learning, but it means build success does not imply functional firmware.

## First Optimization Applied

Selected optimization: scheduler / queue robustness.

Changed `components/scheduler/scheduler.c` to:

* assert contradictory queue inputs early.
* assert `ucQueueCount <= SchedQueueMax`.
* assert the `queueSlots[]` mapping count matches `SchedQueueMax`.
* assert each queue slot, item count, and item size before creating queues.
* log and fail fast if `xQueueCreate()` returns `NULL`.
* assert task name, task function, and stack size before task creation.
* check `xTaskCreate()` return value and fail fast with an error log if task creation fails.

This preserves the existing public scheduler API and keeps the change localized.

## Suggested Next Optimization Order

1. Connect the minimal keyboard-to-HID path:
   `keyboard_scan()` -> `keyboard_get_events()` -> `qhKeyboardHid` -> `hid_keyboard_report()`.
2. Decide a temporary keymap strategy for matrix row/col to HID Usage ID.
3. Extract or centralize the shared I2C0 bus before both display and pose use it for real runtime reads.
4. Decide whether `managed_components/` should be committed, ignored, or documented as copied offline dependency material.
5. Revisit `keyboard_scan()` overflow behavior once the main path works.

## Verification

* `git diff --check` passed during the handoff optimization.
* Initial `idf.py build` failed because this shell did not have the ESP-IDF environment activated. `idf.py` looked for `C:\Users\lenovo\.espressif\python_env\idf5.5_py3.12_env\Scripts\python.exe`, while the installed Python venv is `C:\Espressif\tools\python\v5.5.4\venv`.
* Working build invocation for this Codex shell:

```powershell
$env:IDF_TOOLS_PATH='C:\Espressif'
$env:IDF_PYTHON_ENV_PATH='C:\Espressif\tools\python\v5.5.4\venv'
$env:IDF_PYTHON_CHECK_CONSTRAINTS='0'
$script = C:\Espressif\tools\python\v5.5.4\venv\Scripts\python.exe D:\ESP-IDF-V5.5.4\v5.5.4\esp-idf\tools\activate.py --export | Select-Object -First 1
powershell -ExecutionPolicy Bypass -NoProfile -Command ". '$script'; cd 'D:\a_colleage\smatrkeyboard'; idf.py build"
```

* After suppressing unused `ctx` variables in app task stubs, `idf.py build` passed and generated `build/smartkb.bin`.
