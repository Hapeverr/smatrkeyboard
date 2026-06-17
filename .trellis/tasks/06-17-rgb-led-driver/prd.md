# RGB LED Driver Module

## Goal

Add a SmartKB RGB LED module with a device-layer driver and an app-layer task so the firmware can control the onboard RGB LED on IO47. The driver should expose a rich enough API for later personalization, such as static colors, brightness, blink, breathing, and simple status effects.

## What I Already Know

* The user noticed an RGB LED in the schematic and wants this module implemented.
* The RGB LED data pin is on IO47.
* The provided schematic crop labels the net as `RGB` and shows one MCU pin.
* The user confirmed the RGB LED is WS2812B controlled by a single GPIO.
* The repo is an ESP-IDF SmartKB firmware project using device/app layering.
* Existing modules follow `components/<module>/<module>_device.c` plus `components/<module>/include/<module>_device.h` for device code, and `main/app/<module>_app.c/.h` for FreeRTOS task code.
* Hardware constants belong in `main/config.h`; device files should not hardcode pin numbers.
* `main/task_table.c` registers every task and queue declaratively.
* If a new queue is added, it must be synchronized across `config.h`, `components/scheduler/scheduler.c`, and `main/task_table.c`.
* `main/idf_component.yml` currently depends on TinyUSB and Waveshare SSD1309 only; there is no LED strip dependency in the repo.
* `managed_components/` currently does not include an LED strip component.
* ESP-IDF v5.5.4 local examples use `espressif/led_strip: "^3.0.0"` and `led_strip_new_rmt_device()` for addressable LEDs.

## Assumptions

* The LED is driven by WS2812B timing on one data pin, GPIO47.
* There is one RGB LED for this task, not a strip with multiple LEDs.
* The preferred implementation should avoid network-only dependencies if possible, because this repo has previously needed offline component handling.

## Open Questions

* None. MVP scope selected by user: driver API + RGB app task + command queue + basic effects.

## Requirements

* Add a new `rgb` device component under `components/rgb/`.
* Add `main/app/rgb_app.c` and `main/app/rgb_app.h`.
* Add `RGB_GPIO GPIO_NUM_47` and related timing/config macros to `main/config.h`.
* Register the RGB task in `main/task_table.c`.
* Add an RGB command queue and wire it through scheduler context:
  * `stSchedCtxTdf`
  * `emSchedQueueIdTdf`
  * `components/scheduler/scheduler.c` `queueSlots[]`
  * `main/task_table.c` `queueTable[]`
* Expose rich device-layer APIs for future personalization:
  * initialize / deinitialize if supported by the implementation
  * set raw RGB color
  * set HSV color
  * set brightness
  * turn off
  * show/apply current state
  * simple helper constructors or command types for app use
* Define command/effect types for:
  * off
  * solid color
  * blink
  * breath
* Keep the RGB device layer free of FreeRTOS task/queue logic.
* Implement `task_rgb()` as the asynchronous owner of queued RGB effects.
* Provide an app-layer helper such as `rgb_send_command()` for other tasks to enqueue RGB commands safely.
* Boot behavior must be quiet and predictable; the LED should initialize off and should not flash random colors during init.

## Acceptance Criteria

* [ ] `components/rgb/` builds as an ESP-IDF component.
* [ ] `main/app/rgb_app.c/.h` builds and follows the app aggregate include pattern.
* [ ] `RGB_GPIO` is defined in `main/config.h` as `GPIO_NUM_47`.
* [ ] RGB task is registered through `taskTable[]`.
* [ ] RGB command queue is added and `stSchedCtxTdf`, `emSchedQueueIdTdf`, `queueSlots[]`, and `queueTable[]` are all synchronized.
* [ ] Public APIs allow static color, brightness, HSV, off, and at least one effect-oriented command path.
* [ ] App command path supports off, solid, blink, and breath commands.
* [ ] `task_rgb()` logs startup and runs without blocking unrelated tasks.
* [ ] Boot leaves the LED off unless an RGB command is explicitly sent.
* [ ] `git diff --check` passes.
* [ ] `idf.py build` passes.

## Definition of Done

* Code follows existing device/app layering and scheduler registration conventions.
* Build passes with zero errors.
* New behavior is documented in a firmware spec if it establishes a reusable RGB contract.
* The final implementation does not rely on unverified external memory; decisions are backed by repo files, ESP-IDF APIs, or user confirmation.

## Out of Scope

* Per-key RGB matrix lighting.
* Cloud-controlled lighting.
* Persistent user profiles in NVS.
* Hardware validation of exact LED color order if the part number remains unknown.

## Technical Approach

Recommended initial approach: use the official `espressif/led_strip` component with its RMT backend (`led_strip_new_rmt_device`) for WS2812B output on GPIO47. This fits a one-pin WS2812B LED better than LEDC PWM, which is already used for the buzzer but would require separate R/G/B pins.

The app layer will expose a command queue for non-blocking effects such as blink and breathing. Static color APIs remain available in the device layer for direct use, but normal cross-module control should go through `task_rgb()` via `ctx->qhRgbCommand`.

If the component registry cannot be reached during build, fallback is to vendor or implement a small repo-local RMT WS2812B encoder, but that is not the preferred first path because the official component reduces timing risk.

## Decision (ADR-lite)

**Context**: The schematic/user input points to a one-pin RGB LED on IO47. Existing SmartKB modules separate hardware code from FreeRTOS task code and use scheduler tables for tasks/queues.

**Decision**: Use WS2812B single-wire RGB semantics on GPIO47. Include driver APIs, an RGB app task, a scheduler command queue, and basic `solid` / `blink` / `breath` effects in the MVP.

**Consequences**: WS2812B timing enables a rich single-pin API. The driver backend should remain isolated so app-layer APIs stay stable if the RMT implementation changes later. Adding a command queue touches the scheduler/config/task table, but keeps future modules from calling RGB task internals directly.

## Technical Notes

* Inspected `main/config.h`, `main/task_table.c`, `components/scheduler/scheduler.c`, `components/buzzer/`, `main/app/buzzer_app.c`.
* Relevant specs read:
  * `.trellis/spec/backend/directory-structure.md`
  * `.trellis/spec/backend/quality-guidelines.md`
  * `.trellis/spec/firmware/index.md`
* Existing buzzer module is the closest pattern for device-layer hardware init plus app-layer command handling.
* `main/idf_component.yml` has no current LED strip dependency.
* `managed_components/` has no current LED strip component.
* Local reference: `D:\ESP-IDF-V5.5.4\v5.5.4\esp-idf\examples\get-started\blink\main\idf_component.yml` declares `espressif/led_strip: "^3.0.0"`.
* Local reference: `D:\ESP-IDF-V5.5.4\v5.5.4\esp-idf\examples\get-started\blink\main\blink_example_main.c` uses `led_strip_set_pixel()`, `led_strip_refresh()`, and `led_strip_clear()`.
