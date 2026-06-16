# brainstorm: MPU6050 pose driver

## Goal

Implement the MPU6050 pose sensor path so SmartKB can wake and configure the
IMU, read raw accelerometer/gyroscope data over the existing shared I2C0 bus,
compute pitch/roll in the pose app every 50 ms, and publish `pose_data_t` to the
existing display queue.

## What I already know

* User wants `pose_device.c/h` to wake the MPU6050, configure accelerometer
  full-scale to +/-2g and gyro full-scale to +/-250 deg/s, and add
  `pose_read_all()` that performs one 14-byte I2C register read for 6-axis data.
* User wants `pose_app.c` to read every 50 ms, compute pitch/roll with `atan2`,
  set yaw to 0, and send the result to the display queue with `xQueueSend`.
* ESP-IDF v5.x `i2c_master_transmit()`, `i2c_master_receive()`, and
  `i2c_master_transmit_receive()` operate on an
  `i2c_master_dev_handle_t`, not the shared bus handle. `pose_init()` must call
  `i2c_master_bus_add_device()` and keep the returned device handle.
* Current `components/pose/pose_device.c` is a probe-only stub using
  `i2c_master_probe()` on the shared I2C0 bus.
* Current `main/app/pose_app.c` only logs startup and delays every 50 ms.
* `main/config.h` already defines `MPU6050_I2C_ADDR`, `I2C0_TIMEOUT_MS`, and a
  shared queue handle `qhPoseDisplay`.
* `main/task_table.c` already creates `SchedQueuePoseDisplay` with item size
  `sizeof(pose_data_t)`, max depth 16, producer `pose`, and consumer `display`.
* `display_app.c` currently does not consume `qhPoseDisplay`; it renders static
  OLED lines plus a counter.
* Firmware spec requires I2C peripherals to use `i2c_bus_get_handle()` and not
  create another master bus. Only `components/i2c/i2c_bus.c` may call
  `i2c_new_master_bus()`.
* Backend spec says module-specific data types should live in the module device
  header rather than `config.h`; current `pose_data_t` is still in `config.h`.

## Assumptions (temporary)

* `pose_read_all()` will return raw signed 16-bit accelerometer and gyro values;
  scaling to g or deg/s is not required for the MVP pitch/roll calculation.
* Pitch/roll should use accelerometer-only formulas for MVP; no gyro integration
  or complementary filtering in this task.
* Queue send should be non-blocking or short-timeout so the pose task does not
  stall if display is not consuming yet.
* If MPU6050 init or reads fail, code should return/log ESP-IDF errors rather
  than silently inventing pose values.

## Open Questions

* None.

## Requirements (evolving)

* `pose_init()` must fetch the shared I2C0 bus with `i2c_bus_get_handle()`.
* `pose_init()` must fail fast if the shared bus is unavailable.
* `pose_init()` must create and retain an MPU6050 `i2c_master_dev_handle_t` with
  `i2c_master_bus_add_device()`.
* `pose_init()` must wake MPU6050 from sleep by writing `PWR_MGMT_1 = 0x00`.
* `pose_init()` must configure accelerometer full-scale range to +/-2g by
  writing `ACCEL_CONFIG = 0x00`.
* `pose_init()` must configure gyro full-scale range to +/-250 deg/s by writing
  `GYRO_CONFIG = 0x00`.
* Device-layer I2C reads/writes must use the MPU6050 device handle, not the bus
  handle.
* Add a device-layer API that reads the MPU6050 data registers starting at
  `ACCEL_XOUT_H` in a single 14-byte transaction.
* `task_pose()` must call the read API every 50 ms, compute pitch and roll with
  `atan2`, set yaw to 0, and send `pose_data_t` to `ctx->qhPoseDisplay`.
* `task_display()` must consume `ctx->qhPoseDisplay` and show pitch/roll on the
  OLED so the MVP can be observed on hardware.
* Keep `pose_data_t` in `main/config.h` for this task to stay aligned with the
  current queue framework already built in the repo.
* Device layer must not call FreeRTOS queue APIs or contain task loop logic.
* App layer must not directly manipulate MPU6050 registers.

## Acceptance Criteria (evolving)

* [ ] `pose_device.h` exposes `pose_init()` and a read API for all raw sensor
      values.
* [ ] `pose_device.c` contains one `i2c_master_bus_add_device()` call for the
      MPU6050 and does not call `i2c_new_master_bus()`.
* [ ] MPU6050 register writes configure `PWR_MGMT_1`, `ACCEL_CONFIG`, and
      `GYRO_CONFIG` as required.
* [ ] MPU6050 raw data read uses one 14-byte read from `ACCEL_XOUT_H`.
* [ ] `pose_app.c` reads at 50 ms cadence and sends `pose_data_t` to
      `ctx->qhPoseDisplay`.
* [ ] `display_app.c` receives pose queue messages and renders pitch/roll to
      OLED lines without blocking the display task indefinitely.
* [ ] `git diff --check` passes.
* [ ] `idf.py build` passes.

## Definition of Done

* Implementation follows device/app layering.
* Lint/build checks pass with no new warnings.
* Specs or handoff notes are updated if the implementation discovers new
  project conventions or ESP-IDF I2C gotchas.
* MVP scope and out-of-scope behavior are explicit.

## Out of Scope (explicit)

* Gyro integration, yaw estimation, complementary filter, Kalman filter, or
  calibration workflow unless explicitly added to MVP.
* Hardware verification of pitch/roll signs and axis orientation in this coding
  pass.
* Reworking the shared I2C bus component.
* Moving `pose_data_t` out of `main/config.h`; this remains a deliberate
  exception for this task to avoid broad framework churn.

## Technical Approach

Device layer:

* Keep a static `i2c_master_dev_handle_t` for MPU6050 in `pose_device.c`.
* Add small register helpers that write one byte and read a burst through
  `i2c_master_transmit()` / `i2c_master_transmit_receive()` using the device
  handle.
* Define explicit MPU6050 register macros in `pose_device.c`.
* Decode big-endian high/low register pairs into signed `int16_t` raw values.

App layer:

* `task_pose()` obtains `stSchedCtxTdf *ctx` from `pvParameters`.
* Loop every 50 ms.
* On successful read, calculate pitch/roll with accelerometer raw values and
  `atan2f`; set yaw to 0.
* Send the result to `ctx->qhPoseDisplay`; handle queue-full cases without
  crashing.
* `task_display()` polls `ctx->qhPoseDisplay`, stores the latest pose sample,
  and renders pitch/roll through `display_printf()`.

## Decision (ADR-lite)

**Context**: ESP-IDF v5 separates I2C bus handles from per-device handles. The
shared I2C0 bus must remain owned by `components/i2c`, while MPU6050 register
IO requires a device handle.

**Decision**: `pose_init()` will use the shared bus handle only to attach an
MPU6050 device with `i2c_master_bus_add_device()`. All MPU6050 register
transactions will use the retained device handle.

**Consequences**: This preserves the one-owner I2C bus contract and avoids the
ESP-IDF v5 handle mismatch. Future I2C sensors should follow the same pattern.

### Display Scope Decision

**Context**: The pose queue already exists, but `display_app.c` currently does
not consume it.

**Decision**: Include display consumption in the MVP so pitch/roll are visible
on the OLED during hardware testing.

**Consequences**: The task touches both pose and display app code. The display
task should poll or short-timeout receive so OLED updates remain responsive.

### Type Placement Decision

**Context**: Backend spec prefers module-specific types in device headers, but
the current scheduler queue framework already uses `pose_data_t` from
`main/config.h`.

**Decision**: Do not move `pose_data_t` in this task. Keep the current
framework shape and implement only the MPU6050 driver/app/display behavior.

**Consequences**: This preserves the existing queue wiring and keeps the change
focused. The known spec mismatch can be revisited in a separate cleanup task.

## Technical Notes

* Existing relevant files inspected:
  * `components/pose/include/pose_device.h`
  * `components/pose/pose_device.c`
  * `main/app/pose_app.c`
  * `main/app/display_app.c`
  * `main/config.h`
  * `main/task_table.c`
  * `components/i2c/include/i2c_bus.h`
  * `components/i2c/i2c_bus.c`
* Relevant specs inspected:
  * `.trellis/spec/firmware/i2c-display-conventions.md`
  * `.trellis/spec/backend/directory-structure.md`
  * `.trellis/spec/backend/quality-guidelines.md`
