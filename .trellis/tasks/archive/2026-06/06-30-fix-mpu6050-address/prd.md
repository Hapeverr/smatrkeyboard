# Fix MPU6050 Address Detection

## Goal

Fix the MPU6050 bring-up failure where firmware logs report that the sensor
address cannot be found. The likely issue is an I2C address mismatch in the
current 7-bit ESP-IDF I2C configuration.

## What I already know

* User reports the current log says the MPU6050 address cannot be found.
* User provided the MPU6050 datasheet path:
  `C:\Users\lenovo\Desktop\C24112_姿态传感器-陀螺仪_MPU-6050_规格书_姿态传感器_陀螺仪_MPU-6050_英文规格书.PDF`.
* The user-provided PDF confirms the MPU-60X0 slave address is 7-bit
  `b110100X`; AD0 low gives `1101000` (`0x68`) and AD0 high gives `1101001`
  (`0x69`).
* User clarified the code originally used `0x68 / 0x69`; that also failed, so
  `0xD0` was only a later experiment, not the original root cause.
* Current repo has a shared I2C0 bus used by SSD1309 OLED and MPU6050.
* `main/config.h` labels device addresses as 7-bit addresses.
* `git diff` shows `main/config.h` was changed from `0x68 / 0x69` to
  `0xD0 / 0x68` in the current dirty working tree.
* `components/pose/pose_device.c` probes both addresses in order with
  `i2c_master_probe(bus_handle, addrs[i], I2C0_TIMEOUT_MS)`.
* `components/pose/pose_device.c` attaches the selected address using
  `i2c_device_config_t` with `.dev_addr_length = I2C_ADDR_BIT_LEN_7`.
* Existing comments in `components/i2c/i2c_bus.c` say MPU6050 address should be
  `0x68`.
* Firmware spec requires I2C peripherals to use the shared bus handle, attach a
  device handle, and use 7-bit addresses from `main/config.h`.
* Archived MPU6050 pose-driver task also assumed a 7-bit `0x68` MPU6050
  address.
* Archived I2C/OLED handoff says `SDA_S3` is ESP32-S3 `IO8`, `SCL_S3` is
  `IO9`, OLED and MPU6050 share the same I2C bus, and code kept probing `0x68`.
* User flashed the diagnostic firmware. Runtime scan found only `0x3C` (OLED),
  then `0x68` and `0x69` both returned `ESP_ERR_NOT_FOUND`.
* The repo schematic text extraction shows U4 is MPU-6050, OLED1 is on `SDA` /
  `SCL`, and the I2C section is labeled as mounting MPU6050 and OLED on IIC.
  It also shows I2C pull-ups `R5/R6 = 4.7k` in the archived handoff.
* User clarified the hardware teammate already re-soldered the MPU6050 once and
  reported hardware checks as OK.
* User copied the standalone MPU6050 test into `D:\a_colleage\temp\oled_test`
  and connected a different MPU6050 module; the same code worked there.
  Hardware teammate has taken the SmartKB board for repair.

## Assumptions (temporary)

* `0xD0` is the 8-bit write address form of the MPU6050 address, while ESP-IDF
  v5 APIs here expect the 7-bit address; however, this is not enough to explain
  the original failure because `0x68 / 0x69` also failed.
* The board is wired with AD0 low, so the expected 7-bit address is `0x68`.
* If AD0 is high on a board variant, the sensor may appear at `0x69`; keeping an
  alternate probe address is useful.
* OLED on the same I2C0 bus ACKs at `0x3C`, so ESP32 IO8/IO9, the I2C
  controller, and basic pull-up behavior are working.
* Because MPU6050 does not ACK at either valid address while OLED does ACK,
  likely causes shift toward MPU6050 hardware/connection/power/AD0/module
  pinout/soldering/device failure rather than firmware address constants.
* With re-soldering already done, the most important remaining checks are
  exact voltage/continuity at the MPU6050 chip pins, especially `VLOGIC`,
  `VDD`, `GND`, `SCL`, `SDA`, and `AD0`, plus schematic-symbol/footprint pin
  mapping.
* Because an external MPU6050 works with the standalone test code, firmware and
  the MPU6050 address/register sequence are considered validated. The remaining
  fault is on the SmartKB board-side MPU6050 hardware path.

## Open Questions

* None. User confirmed diagnostic firmware scope.

## Research References

* [`research/mpu6050-i2c-address.md`](research/mpu6050-i2c-address.md) —
  Datasheet and repo evidence both point to using 7-bit `0x68/0x69`, not
  `0xD0`, with ESP-IDF v5 I2C APIs.

## Requirements (evolving)

* Restore valid 7-bit MPU6050 I2C addresses in `main/config.h`; do not keep
  `0xD0` as a 7-bit address.
* Primary MPU6050 address should match the hardware/default datasheet address.
* Alternate address should cover the AD0-high variant if feasible.
* Preserve the shared I2C0 bus design; do not create a second I2C bus.
* Keep `pose_device.c` using ESP-IDF v5 per-device handles for register IO.
* Add a one-time I2C scan/probe diagnostic around pose init so runtime logs can
  distinguish "OLED only present", "MPU6050 ACKs", and "no devices on bus".

## Acceptance Criteria (evolving)

* [ ] `main/config.h` no longer uses `0xD0` as a 7-bit MPU6050 address.
* [ ] MPU6050 probe attempts include the valid 7-bit default address.
* [ ] Runtime logs make it clear which 7-bit addresses were probed and what
      ESP-IDF error each probe returned.
* [ ] Runtime logs include a one-time I2C scan summary during MPU6050 init.
* [ ] Code remains aligned with `.trellis/spec/firmware/i2c-display-conventions.md`.
* [ ] `git diff --check` passes.
* [ ] Firmware build is attempted, or any build blocker is reported explicitly.
* [ ] User can flash/test and no longer sees "MPU6050 not found" if hardware is
      connected correctly.
* [x] Diagnostic firmware showed only OLED `0x3C`; MPU6050 is not ACKing on the
      shared I2C bus.

## Definition of Done

* The root cause is explained in terms of 7-bit vs 8-bit I2C addresses.
* Code changes are limited to restoring MPU6050 7-bit addresses and adding
  targeted one-time I2C diagnostics.
* Relevant Trellis spec/task context is preserved.
* Build/check results are reported.

## Out of Scope

* Reworking the pose algorithm, pitch/roll math, buzzer behavior, OLED layout,
  or queue wiring.
* Changing I2C pins unless hardware evidence shows the bus pins are wrong.
* Full hardware validation inside Codex; final confirmation still requires board
  flashing/runtime logs from the user.

## Technical Notes

* Relevant files inspected:
  * `main/config.h`
  * `components/pose/pose_device.c`
  * `components/pose/include/pose_device.h`
  * `components/i2c/i2c_bus.c`
  * `main/app/pose_app.c`
  * `.trellis/tasks/archive/2026-06/06-16-mpu6050-pose-driver/prd.md`
* Relevant specs inspected:
  * `.trellis/spec/firmware/index.md`
  * `.trellis/spec/firmware/i2c-display-conventions.md`
  * `.trellis/spec/firmware/buzzer-conventions.md`
  * `.trellis/spec/backend/directory-structure.md`

## Decision (ADR-lite)

**Context**: The datasheet and ESP-IDF API require 7-bit `0x68/0x69` addresses,
but the user confirmed those addresses also failed before trying `0xD0`.
Therefore restoring the constants is necessary but not sufficient to diagnose
the actual board failure.

**Decision**: Restore `main/config.h` to 7-bit `0x68/0x69` and add a one-time
I2C scan/probe diagnostic in the MPU6050 init path.

**Consequences**: The next flashed firmware should show whether the shared I2C
bus sees only OLED `0x3C`, sees MPU6050 `0x68/0x69`, or sees no devices. That
keeps the code change small while giving enough runtime evidence to separate
firmware and hardware causes.

## Diagnostic Result

User runtime log showed:

```text
I (710) pose: I2C scan begin (7-bit, 0x03..0x77)
I (720) pose: I2C scan found 0x3C
I (730) pose: I2C scan done, found 1 device(s)
I (730) pose: I2C probe 0x68: ESP_ERR_NOT_FOUND
I (730) pose: I2C probe 0x69: ESP_ERR_NOT_FOUND
E (730) pose: MPU6050 not found at 0x68 or 0x69
```

Interpretation: firmware can talk to the shared I2C bus and sees the OLED, but
the MPU6050 does not ACK at either valid 7-bit address. The next action should
be hardware inspection/measurement on the MPU6050 side.

Additional full-boot log review:

* OLED/display init succeeds before pose init, confirming I2C0 can communicate
  with at least one device.
* Pose task continues running after init failure and logs
  `read failed: ESP_ERR_INVALID_STATE` about once per second. This is expected
  from the current code state but noisy.
* WiFi initially reports disconnect reasons `202` and `205`, then connects and
  gets IP `10.221.112.22`; this is not blocking for the MPU6050 issue.
* Boot logs warn that physical flash is 16MB while the binary image header says
  2MB. Firmware still boots, but flash-size config should be aligned later if
  the project intends to use more than 2MB.
* Buzzer boot test still runs (`temporary buzzer boot test`), which is useful
  for bring-up but should be disabled before final demo firmware if silent boot
  is desired.

Standalone board/module test:

* The MPU6050 test pasted into `D:\a_colleage\temp\oled_test` works with another
  MPU6050 module.
* This confirms the diagnostic code path, ESP-IDF v5 7-bit addressing, WHO_AM_I
  read, wake/config writes, and raw frame reads are correct.
* SmartKB board failure is therefore hardware-side, not a firmware MPU6050
  driver issue.
* User later confirmed the chip itself was bad; replacing the MPU6050 fixed the
  hardware bring-up.

## Software Follow-up

After the MPU6050 hardware was fixed, the posture warning behavior was tuned:

* `SMARTKB_POSE_ENABLED` in `main/config.h` controls whether the pose task is
  built into the scheduler.
* `POSE_TASK_PERIOD_MS` was raised to `100U` so pose data is produced at 10 Hz
  instead of 20 Hz, reducing pressure on the display queue.
* The display task drains all pending pose queue items each refresh and uses
  only the latest sample.
* Queue-full logging for pose display updates was lowered from warning to debug
  because dropping stale pose samples is expected when display is slower than
  the producer.
* Posture warning threshold is now `45.0f` degrees and requires
  `POSE_WARNING_STREAK_COUNT` continuous abnormal samples before beeping.
* Beep duration and cooldown are configured through
  `POSE_WARNING_BEEP_MS` and `POSE_WARNING_COOLDOWN_MS`.
* The one-time I2C scan diagnostic remains available behind
  `SMARTKB_POSE_I2C_SCAN_ON_INIT`, default off.
