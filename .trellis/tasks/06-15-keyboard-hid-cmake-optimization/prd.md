# brainstorm: keyboard hid cmake optimization

## Goal

Review and optimize the existing keyboard scan device code, USB HID device code, and CMake dependency/include structure before implementing the application-layer keyboard-to-HID flow. The intent is to make lower-level modules cleaner, easier to learn, and easier to link from future app-layer files.

## What I Already Know

* The user wants to optimize keyboard scanning and HID driver code first.
* The user also wants to improve CMake linking/include management.
* The user is considering a future application-layer "big library" that app files can link against for simpler header management and learning.
* Application-layer behavior is intentionally deferred for a later task.
* The repo is a Trellis-managed ESP-IDF firmware project for SmartKB.
* Current `main/app/*.c` files are task stubs and are compiled directly into the `main` component.
* Current root `CMakeLists.txt` uses global `include_directories(${CMAKE_CURRENT_SOURCE_DIR}/components/hid)` so TinyUSB can find `tusb_config.h`.
* Current device-layer CMake files use `target_include_directories(${COMPONENT_LIB} PRIVATE ${CMAKE_SOURCE_DIR}/main)` so components can include `config.h`.
* Existing backend spec documents the current convention: device modules live under `components/<module>/`, app task files live under `main/app/`, and `main/CMakeLists.txt` lists each app source directly.
* Existing firmware TinyUSB spec documents the current global `include_directories(components/hid)` workaround as the way TinyUSB finds `tusb_config.h`.
* The user's STM32 reference project uses `APP/bsp_system.h` as a convenience aggregate header that includes HAL/core headers, scheduler, system, and app module headers.
* The user's desired ESP32 equivalent is primarily a "single include entry" like `bsp_system.h`, not necessarily a separate compiled app library.

## Assumptions (Temporary)

* This task should focus on device-layer and build-system cleanup, not product behavior.
* The keyboard-to-HID runtime chain should remain out of scope until the app-layer task.
* CMake changes should preserve ESP-IDF component conventions and avoid hiding real dependencies too much.

## Open Questions

* None currently.

## Requirements (Evolving)

* Inspect keyboard scan implementation and identify safe cleanup or robustness improvements.
* Inspect HID driver implementation and identify safe cleanup or robustness improvements.
* Inspect current CMake dependency/include style and propose a maintainable structure.
* Add or plan an ESP32 equivalent of STM32 `bsp_system.h` so app-layer code can include one project-level header for common declarations.
* Each app-layer `.c` file should include its own app header, and each app header should include the aggregate project header, matching the user's STM32 project style.
* App-to-app communication should follow FreeRTOS queue boundaries, not direct task-to-task function calls.
* Keep app-layer behavior implementation out of this task unless explicitly approved later.
* Preserve device/app layering: device code must not call FreeRTOS task/queue APIs; app code owns task loops and queue communication.
* Preserve `config.h` as the single source for hardware configuration unless a later explicit decision changes that.

## Acceptance Criteria (Evolving)

* [ ] PRD records the chosen scope and CMake direction.
* [ ] Relevant keyboard, HID, CMake, and spec files are inspected before implementation.
* [ ] Optimization plan avoids implementing the keyboard-to-HID app chain in this task.
* [ ] If code changes are made later, `idf.py build` or the known Codex ESP-IDF build invocation passes.

## Definition of Done

* Requirements are confirmed by the user.
* Relevant specs are loaded before implementation.
* Code changes, if any, are verified with available build/check commands.
* Any reusable convention learned from the CMake/app-layer decision is considered for `.trellis/spec/`.

## Out of Scope

* Implementing `task_keyboard()` / `task_hid()` business logic.
* Defining the final keymap from matrix row/col to HID usage ID.
* Hardware-level validation on a physical board.
* Large architecture rewrites unrelated to keyboard/HID/CMake cleanup.

## Technical Notes

* Task directory: `.trellis/tasks/06-15-keyboard-hid-cmake-optimization`
* Inspected keyboard files:
  * `components/keyboard/keyboard_device.c`
  * `components/keyboard/include/keyboard_device.h`
  * `components/keyboard/CMakeLists.txt`
* Inspected HID files:
  * `components/hid/hid_device.c`
  * `components/hid/include/hid_device.h`
  * `components/hid/usb_descriptors.c`
  * `components/hid/usb_descriptors.h`
  * `components/hid/tusb_config.h`
  * `components/hid/CMakeLists.txt`
* Inspected app/build files:
  * `CMakeLists.txt`
  * `main/CMakeLists.txt`
  * `main/app/keyboard_app.c`
  * `main/app/hid_app.c`
  * `main/config.h`
  * `main/task_table.c`
  * `main/task_table.h`
* Inspected specs:
  * `.trellis/spec/backend/directory-structure.md`
  * `.trellis/spec/backend/quality-guidelines.md`
  * `.trellis/spec/firmware/tinyusb-hid-conventions.md`

## Initial Findings

### Keyboard Device

* The basic 6x16 scan model is consistent with the existing spec: row output, column pull-up input, bitmap state, XOR change detection, and device-layer API.
* `MAX_EVENTS_PER_SCAN` is 16 while the matrix can theoretically emit more changed events in one scan. Current code avoids overflow, but if overflow happens it exits before updating all `key_old[]` rows, which can cause repeated stale changes on the next scan.
* `keyboard_get_events()` does not guard `events == NULL` when `max_events > 0`.
* The scan code ignores return values from `gpio_set_level()` inside the hot path. That may be acceptable for speed, but the policy should be explicit.
* Comments are very learning-friendly, but several files are large and dense because teaching notes and implementation are mixed heavily.

### HID Device

* HID code follows the existing TinyUSB spec: Boot Protocol keyboard, no Report ID, 6KRO report, weak callback overrides, LED SET_REPORT currently ignored.
* `hid_init()` logs and returns on `tusb_init()` failure instead of fail-fast. This differs from the scheduler/keyboard init style where fatal init failures generally abort early.
* `hid_keyboard_report()` assumes `keycode` is non-NULL.
* `tud_hid_ready() == false` currently drops reports silently. This matches the current spec, but the app layer must later be designed with that behavior in mind.

### CMake / Include Structure

* Current global `include_directories(components/hid)` is a broad workaround for TinyUSB's `#include "tusb_config.h"` lookup.
* Current per-component `target_include_directories(... ${CMAKE_SOURCE_DIR}/main)` keeps `config.h` reachable but makes every device component depend on `main` include layout.
* Current app layer is not a separate component; `main/CMakeLists.txt` compiles every `main/app/*.c` directly into the `main` component.
* The user's "big app library" idea conflicts with current spec wording, but it may be a reasonable new convention if captured and implemented consistently.

## Reference Project Pattern

The STM32 reference project at `D:\keil5project\STM32_Test\16zhenti` has `APP/bsp_system.h`:

```c
#include "main.h"
#include "gpio.h"
#include "stm32g4xx.h"
#include "lcd.h"

#include "string.h"
#include "stdio.h"
#include "stdarg.h"

#include "scheduler.h"
#include "led_app.h"
#include "system.h"
#include "key_app.h"
#include "lcd_app.h"
#include "adc_app.h"
#include "capture.h"
#include "pwm_app.h"
```

The pattern is: one high-level project header aggregates common framework headers and app module headers so feature files do not need many separate includes.

For ESP-IDF, the same idea should be adapted carefully:

* Use a project header such as `main/app/smartkb_app.h` or `main/bsp_system.h`.
* Keep it as a convenience include for app-layer files.
* Avoid making every low-level device header include it, because that can create circular include dependencies and hide device-layer boundaries.
* Prefer keeping device headers (`keyboard_device.h`, `hid_device.h`, etc.) individually owned by their components, while the aggregate header re-exports the subset app code commonly needs.

## Feasible CMake / Header Directions

### Approach A: Add `bsp_system.h`-Style Aggregate Header Only (Recommended)

* Keep app files in `main/app` for now.
* Add one aggregate header, for example `main/app/smartkb_app.h` or `main/bsp_system.h`.
* App `.c` files can include that one header to get `config.h`, scheduler types, FreeRTOS basics, app task declarations, and selected device APIs.
* Pros: closest to the user's STM32 mental model, small change, easy to learn, no large file movement.
* Cons: must be disciplined about what goes into the aggregate header; over-including everything can hide real dependencies.

### Approach B: Create One `app_layer` Component / Library Later

* Move app-layer source registration into a dedicated component-like library later, after the aggregate header pattern is stable.
* `main` links `scheduler`, `app_layer`, and infrastructure dependencies.
* Pros: cleaner long-term CMake ownership.
* Cons: larger structural change and less directly related to the immediate "one header" goal.

### Approach C: Do Both Now

* Add the aggregate header and also restructure app files into a separate component/library.
* Pros: reaches the long-term shape immediately.
* Cons: bigger change, easier to mix learning-header cleanup with build-system restructuring.

## Expansion Sweep

* Future evolution: app code will soon grow keymap logic, keyboard-to-HID conversion, display/status routing, and possibly LED/output handling.
* Related scenarios: any app-layer CMake decision should also work for display, pose, wifi, stats, and buzzer tasks, not only keyboard/HID.
* Failure/edge cases: global include paths can hide missing dependencies; overly broad "big library" dependencies can make builds pass even when a module forgot to declare what it uses.

## Decision (ADR-lite)

**Context**: The user's STM32 project uses `APP/bsp_system.h` as a single include entry. The user's goal for SmartKB is the same learning and coding experience: each app implementation file should include one aggregate header instead of manually including many app/device/framework headers.

**Decision**: For this task, implement the aggregate-header approach first. Do not restructure the app layer into a separate compiled library/component yet. Use a `bsp_system.h`-style project header. Each app `.c` file should include its own app header, and each app header should include `bsp_system.h`.

**Consequences**:

* This directly matches the user's STM32 workflow and keeps the result intuitive: `keyboard_app.c` includes `keyboard_app.h`, and `keyboard_app.h` brings in common project dependencies through `bsp_system.h`.
* CMake restructuring can stay small for now.
* The aggregate header must avoid circular include problems and should be treated as an app-layer convenience header, not something low-level device headers include.
* To avoid circular aggregation, `bsp_system.h` should not include every `*_app.h`; app headers include `bsp_system.h` instead.
* Unlike the STM32 reference project, SmartKB will not make app modules depend on each other through the aggregate header. Cross-app behavior should use `stSchedCtxTdf` queue handles and FreeRTOS queues.
* A future `app_layer` component/library remains possible after app logic grows.

## Final Confirmation Draft

**Goal**: Optimize keyboard/HID lower-level code and introduce a FreeRTOS-friendly `bsp_system.h` aggregate header pattern before writing application-layer behavior.

**Requirements**:

* Add a SmartKB `bsp_system.h`-style aggregate header for app-layer convenience.
* Update app headers so each `*_app.h` includes the aggregate header.
* Keep each `*_app.c` including its own app header only.
* Do not include all app headers from `bsp_system.h`.
* Keep app-to-app communication through FreeRTOS queues and `stSchedCtxTdf`, not direct calls to other task functions.
* Review/optimize keyboard scan and HID device code for safe robustness improvements.
* Review/optimize CMake include/link style only as needed to support the aggregate header and TinyUSB config cleanliness.

**Acceptance Criteria**:

* [x] App `.c` files compile while including only their own `.h`.
* [x] App `.h` files get common project dependencies through `bsp_system.h`.
* [x] `bsp_system.h` avoids app-header circular aggregation.
* [x] Keyboard scan robustness issues are addressed or explicitly documented if deferred.
* [x] HID robustness issues are addressed or explicitly documented if deferred.
* [x] `idf.py build` passes using the known Codex ESP-IDF environment invocation.

## Implementation Notes

* Added `main/bsp_system.h` as the app-layer aggregate include.
* Updated all `main/app/*_app.h` files to include `bsp_system.h`.
* Updated all `main/app/*_app.c` files so they include only their own app header.
* Kept `bsp_system.h` free of `*_app.h` includes; app-to-app communication remains queue-based.
* Improved `keyboard_scan()` overflow handling so the scan snapshot is still synchronized and a warning is logged when events are dropped.
* Added fail-fast assertions for invalid `keyboard_get_events()` and `hid_keyboard_report()` pointers.
* Updated backend specs to record the new aggregate include convention and FreeRTOS queue boundary.

## Verification

* `git diff --check` passed.
* Include checks confirmed app `.c` files include only their own app header.
* `idf.py build` passed and generated `build/smartkb.bin`.
* Build emitted existing environment warnings about ESP-IDF git safe.directory ownership and missing ccache, but no project compile/link errors.

**Out of Scope**:

* Implementing the keyboard-to-HID application chain.
* Direct app-to-app task calls.
* Moving app files into a separate `app_layer` component in this task.
