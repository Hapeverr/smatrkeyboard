# brainstorm: finish buzzer driver

## Goal

Finish the SmartKB buzzer driver and app path so the passive buzzer connected
to ESP32-S3 GPIO10 can produce controlled alarm tones through LEDC PWM. The MVP
should expose reusable APIs/commands for other app tasks to request a beep with
frequency and duration, without binding the buzzer to every keyboard press.

## What I already know

* User wants the buzzer driver finished next and asked to reference the
  schematic before proposing and implementing the plan.
* User clarified that keypress beeps would be too noisy and should not be the
  MVP trigger.
* Original product idea uses the buzzer as an alarm when the user's posture is
  wrong; the exact posture alarm policy can come later.
* Project context from the user: this is a rough competition project for the
  July undergraduate embedded contest, in the AIoT track. The immediate focus is
  finishing the remaining drivers and full keyboard path; AI features are still
  undecided and should be explored after the hardware/software base works.
* Existing module files already exist:
  * `components/buzzer/buzzer_device.c`
  * `components/buzzer/include/buzzer_device.h`
  * `main/app/buzzer_app.c`
  * `main/app/buzzer_app.h`
* `buzzer_init()` already configures LEDC timer/channel with duty 0.
* `task_buzzer()` is currently a TODO loop and does not consume commands or
  drive sound.
* `main/config.h` defines `BUZZER_GPIO = GPIO_NUM_10`,
  `BUZZER_LEDC_TIMER = LEDC_TIMER_0`, `BUZZER_LEDC_CH = LEDC_CHANNEL_0`,
  low-speed LEDC mode, 1 kHz default frequency, and 8-bit resolution.
* Schematic `docs/hardware/SCH_Schematic1_2026-06-15.pdf` page 1 shows the
  buzzer circuit:
  * BUZZER signal comes from ESP32-S3 IO10.
  * BUZZER goes through R7 = 4.7k to SS8050 transistor base.
  * R8 = 10k pulls the base down.
  * BUZZER1 is marked 4 kHz and is powered from VCC+3.3V.
  * SS8050 is a low-side switch, so a high GPIO/PWM signal turns the buzzer on.
  * D1 = 1N4148W is placed as a reverse/flyback protection diode.
* Existing scheduler context has keyboard, HID, display, pose, and WiFi queues,
  but no buzzer queue yet.
* Existing app-to-app communication rule is FreeRTOS queue, not direct task calls.

## Assumptions (temporary)

* The buzzer is passive, or at least PWM-capable, because the schematic marks
  `BUZZER1 4kHz` and the existing code already uses LEDC PWM.
* 4 kHz should be the main audible tone because the schematic labels the buzzer
  as 4 kHz.
* The buzzer should be idle by default; no automatic keyboard click is needed.
* Other app tasks, especially future pose/posture logic, should be able to
  request buzzer alarms through an API/queue command.
* The buzzer task should not block producer tasks; queue sends should be
  non-blocking and buzzer timing should be handled inside `task_buzzer()`.

## Open Questions

* None.

## Requirements (evolving)

* Keep hardware PWM operations in `components/buzzer/`.
* Keep FreeRTOS queue receive and beep sequencing in `main/app/buzzer_app.c`.
* Use `BUZZER_GPIO` and LEDC config macros from `main/config.h`; do not
  hardcode GPIO or LEDC identifiers elsewhere.
* Add a `buzzer_command_t` or equivalent command type for app-layer sound
  requests. The command must include frequency and duration; duty/volume can be
  included as a simple percentage.
* Add a generic buzzer command queue in:
  * `stSchedCtxTdf`
  * `emSchedQueueIdTdf`
  * scheduler `queueSlots[]`
  * `queueTable[]`
* Do not connect keyboard key-down/key-up events to the buzzer in this task.
* Do not play a boot/self-test beep; buzzer must stay silent unless another
  task sends a command or direct device API is explicitly called.
* Provide a short default alarm/click command helper, likely 4 kHz for about
  100-200 ms, so future posture logic can request an alert without knowing LEDC
  details.
* Ensure buzzer off state is duty 0.
* Fail safely: invalid/null command pointers or queue handles must not crash
  the task.

## Acceptance Criteria (evolving)

* [x] `buzzer_device.h` exposes APIs to turn PWM tone on/off or play by
      frequency/duty primitive.
* [x] `buzzer_device.c` can set 4 kHz PWM and stop it by duty 0.
* [x] `task_buzzer()` consumes buzzer commands from a scheduler-created queue.
* [x] No keypress path triggers buzzer sound by default.
* [x] No startup/self-test beep is played by default.
* [x] New buzzer command queue is wired in `config.h`, `scheduler.c`, and
      `task_table.c`.
* [x] A future app such as `pose_app.c` can send a command through the scheduler
      context without touching LEDC directly.
* [x] App `.c` files continue to include only their own app header.
* [x] Device layer does not call FreeRTOS queue APIs or contain task loop logic.
* [x] `git diff --check` passes.
* [x] `idf.py build` passes.

## Definition of Done

* Implementation follows device/app layering.
* Build passes with no new warnings.
* PRD and task context are updated with the confirmed design.
* Spec update is considered if the buzzer work reveals a reusable PWM/audio
  convention.
* Hardware-test notes are recorded if any behavior is uncertain without the
  board.

## Out of Scope (explicit)

* Keyboard click sounds.
* Boot/self-test sound.
* Melody player, multi-note queue scripting, volume UI, or settings persistence.
* Complex audio mixing or concurrent sound sources.
* Moving unrelated queue/data types out of `config.h`.
* Reworking keyboard scan or HID report logic.
* Defining the final AI/posture alarm policy; this task only provides the
  buzzer primitive it can use later.

## Technical Approach

Recommended MVP:

* Extend the buzzer device API with low-level primitives:
  * `buzzer_start(uint32_t freq_hz, uint8_t duty_percent)`
  * `buzzer_stop(void)`
* Define a compact `buzzer_command_t` in `buzzer_device.h` with frequency,
  duration, and duty.
* Add `qhBuzzerCommand` as a generic buzzer command queue.
* In `task_buzzer()`, receive commands, start PWM, delay for the command
  duration, then stop PWM.
* Use a bounded queue and non-blocking send helper so future producer tasks do
  not stall.

## Decision (ADR-lite)

**Context**: The schematic confirms a GPIO-driven NPN low-side buzzer circuit on
IO10, and the existing code already initializes LEDC PWM. The missing part is
the runtime control path.

**Decision**: Use LEDC PWM from the device layer and queue-driven beep commands
from app tasks. The MVP will not bind buzzer output to keypresses; it will
provide a reusable command path for future posture/AI alarm logic and remain
silent on boot.

**Consequences**: This matches the existing scheduler architecture and makes the
buzzer available without adding noisy behavior. It adds one queue and touches
the scheduler context, so `config.h`, `scheduler.c`, and `task_table.c` must be
kept in sync. Actual posture/AI alarm conditions remain a later task.

## Technical Notes

* Files inspected:
  * `components/buzzer/buzzer_device.c`
  * `components/buzzer/include/buzzer_device.h`
  * `main/app/buzzer_app.c`
  * `main/app/buzzer_app.h`
  * `main/config.h`
  * `main/task_table.c`
  * `components/scheduler/scheduler.c`
  * `components/scheduler/include/scheduler.h`
  * `main/app/keyboard_app.c`
  * `components/keyboard/include/keyboard_device.h`
  * `docs/hardware/SCH_Schematic1_2026-06-15.pdf`
  * `build/schematic_review/page-1.png`
* Relevant specs inspected:
  * `.trellis/spec/backend/directory-structure.md`
  * `.trellis/spec/backend/quality-guidelines.md`
  * `.trellis/spec/firmware/index.md`
* Scheduler spec requires new queues to be added in three places:
  `config.h`, `scheduler.c` queueSlots, and `task_table.c` queueTable.
* Added `.trellis/spec/firmware/buzzer-conventions.md` to preserve the buzzer
  API, queue, and hardware contracts for future posture/AI alarm work.
