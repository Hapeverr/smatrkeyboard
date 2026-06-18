# Complete Custom Keyboard Core

## Goal

Polish the current firmware from a driver-complete prototype into a usable custom keyboard before starting the IoT/cloud task. The first step is to identify unfinished or intentionally deferred keyboard features from repo evidence, then converge on an MVP completion scope.

## What I already know

* User wants to finish the local/custom keyboard experience first, then handle IoT in a later task.
* Current repository has completed or mostly completed drivers for keyboard scan, USB HID, OLED display, MPU6050 pose, buzzer, WiFi, RGB LED, scheduler, and NVS-backed stats scaffolding.
* Historical `06-15-minimal-keyboard-mvp/prd.md` explicitly scoped out layers, combos, macros, remapping UI, NKRO, RGB, display integration, and wireless behavior.
* Historical `06-15-minimal-keyboard-mvp/prd.md` says `Fn` is reserved in the keymap but does not need layer behavior in the first implementation.
* `main/app/keymap.h` still defines `KC_FN` as a reserved layer-switch key, and `main/app/hid_app.c` intentionally ignores `KC_FN`.
* `main/task_table.c` creates queue entries for `SchedQueueKbdStats` and `SchedQueueKbdDisplay`, but `main/app/keyboard_app.c` currently only sends keyboard events to `ctx->qhKeyboardHid`.
* `main/app/stats_app.c` is a real scheduled task but currently contains only a TODO loop for dequeuing keyboard events, computing WPM, and persisting to NVS.
* `components/stats/stats_device.c` only opens/closes the NVS namespace today; it has no public stats state API yet.
* `main/app/display_app.c` consumes pose and WiFi display queues, but it does not consume `ctx->qhKeyboardDisplay`.
* `main/config.h` still has placeholder WiFi SSID/password values, but IoT/WiFi behavior is out of scope for this task unless it blocks the keyboard experience.
* `main/config.h` has `ROW_NUM 6` marked as needing hardware confirmation, but archived minimal keyboard PRD and schematic-derived notes already document a 6x17 matrix.
* `components/display/display_device.c` still has a hardware-verification TODO for OLED mirror values. This is likely board-validation work, not a keyboard feature gap.
* `components/hid/hid_device.c` returns 0 for TinyUSB `get_report`, with a comment that this intentionally stalls an unsupported request. This appears acceptable for boot keyboard MVP unless host testing proves otherwise.

## Candidate Missing Features

### Strong candidates for this task

* **Fn layer behavior**: `KC_FN` exists but does nothing. A custom keyboard should at least support one function layer for navigation/media/lighting/system controls.
* **Keyboard stats/WPM pipeline**: scheduler queue and stats task exist, but keyboard events are not sent to stats and the stats app is empty.
* **Keyboard OLED status**: queue exists from keyboard to display, but neither producer nor consumer is wired. Useful local keyboard status can include last key, WPM, layer, lock/status, or mode.
* **Keyboard event fan-out**: keyboard events should probably go to HID, stats, and display queues without blocking the scan loop.
* **RGB/buzzer local feedback integration**: RGB and buzzer modules exist but no keyboard-local behavior currently drives them. Possible uses: layer indication, caps/Fn state, startup/test feedback, or alert feedback.

### Likely out of this task

* IoT/cloud upload, MQTT, HTTP, remote configuration, and WiFi credential UX.
* Full remapping UI or persistent user keymap editor.
* NKRO/composite HID changes unless 6KRO becomes a confirmed limitation.
* Hardware-only confirmation tasks such as OLED mirroring or matrix row count validation unless code inspection finds a real inconsistency.

## Assumptions

* The next implementation should stay within the current ESP-IDF C firmware and existing device/app queue architecture.
* We should avoid overbuilding a full QMK clone in one task; instead make the current board feel like a real local custom keyboard.
* Non-blocking queue sends remain the default for keyboard scan fan-out so a full stats/display queue cannot stall HID scanning.

## Open Questions

* None blocking. Final PRD confirmation pending.

## Requirements (evolving)

* Preserve existing keyboard-to-HID behavior.
* Keep device-layer hardware APIs separate from app-layer FreeRTOS task and queue logic.
* Treat IoT/cloud behavior as a follow-up task, not part of this keyboard-completion MVP.
* Prefer repo-backed unfinished paths over inventing unrelated features.
* Implement the local custom-keyboard closure MVP:
  * Fn layer behavior.
  * Fn layer uses the practical control-layer approach: navigation/system helpers plus local RGB/buzzer/display controls.
  * Keep a small extension point for future one-key or two-key macros without implementing a full macro engine in this task.
  * Keyboard event fan-out to HID, stats, and display.
  * Basic WPM/key statistics.
  * OLED keyboard-first status display.
  * Simple RGB layer/status indication.
* OLED static/main screen should prioritize:
  * WiFi status.
  * Keyboard display: show the latest pressed key name/letter.
  * Layer/stat lines as space allows.
* Pose/orientation should not be a permanent static screen. It should temporarily occupy OLED only when the posture is abnormal or warning-worthy.
* WPM/stat implementation may follow the AI-recommended minimal useful design.

## Acceptance Criteria (evolving)

* [ ] Identified deferred keyboard features are documented with file references.
* [ ] MVP scope is confirmed before implementation.
* [ ] Fn layer changes behavior while preserving the base layer.
* [ ] Fn implementation leaves an obvious place to add future macro keycodes/actions.
* [ ] Stats task consumes keyboard events and exposes usable local metrics.
* [ ] OLED normally shows WiFi plus keyboard-local status, including the latest pressed key.
* [ ] Pose display only temporarily overrides the keyboard screen when pose is abnormal.
* [ ] RGB provides a simple keyboard-local status indication.
* [ ] Keyboard event fan-out does not block the scan loop.
* [ ] `idf.py build` passes after implementation.
* [ ] Relevant Trellis spec/context files are attached before implementation starts.

## Definition of Done

* Tests/build checks run where available.
* Documentation/spec notes updated if a new convention is established.
* No unrelated dirty files are committed.
* IoT work remains explicitly deferred to the next task.

## Out of Scope

* MQTT/HTTP/cloud telemetry and WiFi credential management.
* Full graphical/web keymap editor.
* Large HID descriptor redesign unless needed for the selected MVP.
* Physical hardware validation that cannot be proven from repository files.

## Technical Notes

* Relevant files inspected:
  * `main/app/keyboard_app.c`
  * `main/app/hid_app.c`
  * `main/app/keymap.h`
  * `main/app/display_app.c`
  * `main/app/stats_app.c`
  * `components/stats/stats_device.c`
  * `components/stats/include/stats_device.h`
  * `main/config.h`
  * `main/task_table.c`
  * `components/scheduler/scheduler.c`
  * `components/keyboard/keyboard_device.c`
  * `components/keyboard/include/keyboard_device.h`
  * `components/display/include/display_device.h`
* Relevant history inspected:
  * `.trellis/tasks/archive/2026-06/06-15-minimal-keyboard-mvp/prd.md`
  * `.trellis/tasks/archive/2026-06/06-15-codex-handoff-review/handoff-review.md`
  * `.trellis/tasks/archive/2026-06/06-17-learn-buzzer-wifi-rgb-api/prd.md`
* Relevant specs inspected:
  * `.trellis/spec/firmware/index.md`
  * `.trellis/spec/backend/index.md`

## Decision (ADR-lite)

**Context**: The repo already contains deferred local keyboard paths (`KC_FN`, stats queue/task, keyboard display queue, RGB command queue), while IoT is explicitly planned as the next task.

**Decision**: Implement the local custom-keyboard closure MVP first: Fn layer, event fan-out, WPM/stats, OLED keyboard status, and simple RGB status indication.

**Consequences**: This makes the firmware feel like a real local custom keyboard before cloud work begins. It intentionally avoids web remapping, IoT upload, and larger HID redesign in this task.

## Fn Layer Decision

**Context**: `KC_FN` already exists as a reserved key and is ignored by the current HID report builder. The user wants a practical local keyboard layer now, while preserving room for one or two future macro definitions.

**Decision**: Implement the MVP Fn layer as a practical control layer. Keep the implementation structured around explicit action/keycode handling so future macro actions can be added without rewriting the HID path.

**Initial intended bindings**:

* Fn + arrow keys: navigation helpers such as Home/End/Page Up/Page Down.
* Fn + selected number/function keys: local keyboard controls such as RGB mode/color/brightness and optional buzzer/display control.
* Fn itself does not emit a HID key.
* Full macro playback, persistent macro storage, and user-editable remapping are out of scope for this task.

**Future macro extension**:

* Reserve a small internal action/keycode range for project-local actions such as `SMARTKB_ACTION_MACRO_1`.
* Add future macro dispatch in the same layer-action path used by RGB/display controls.
* Avoid storing macros in NVS in this task unless explicitly selected later.

## OLED / Stats Decision

**Context**: The current OLED task permanently shows pose values. The user wants the keyboard to feel like the main product: static OLED content should focus on WiFi status and keyboard feedback. Pose is useful as an alert, not as a permanent screen.

**Decision**: Make OLED keyboard-first. Show WiFi status and latest key feedback as the stable baseline. Add layer/stat information where it fits. Pose warnings may temporarily override one or more OLED lines only when the posture is abnormal.

**Consequences**: The OLED becomes a keyboard dashboard instead of a sensor demo. The pose task still remains useful, but as an alert source. WPM/stat details can be implemented minimally and refined later.
