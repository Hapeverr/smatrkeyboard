# Claude Code Handoff - MPU6050 Pose Driver

## Purpose

This file is the handoff marker for Claude Code to teach and review the
MPU6050 pose driver implemented by Codex. Start here, then read the files in
the order below. The user wants a code walkthrough and usage tutorial.

## Current State

Task: `.trellis/tasks/06-16-mpu6050-pose-driver`

Status: implemented, built successfully, committed.

Key commits, newest first:

- `cbd8eaa` - chore(task): document mpu6050 pose driver task
- `c8ea186` - docs(spec): document esp-idf i2c device handle contract
- `455f13c` - feat(pose): add mpu6050 readout and oled pose display

## Read Order

1. `.trellis/tasks/06-16-mpu6050-pose-driver/prd.md`
2. `main/config.h`
3. `components/i2c/include/i2c_bus.h`
4. `components/i2c/i2c_bus.c`
5. `components/pose/include/pose_device.h`
6. `components/pose/pose_device.c`
7. `main/app/pose_app.c`
8. `main/app/display_app.c`
9. `main/task_table.c`
10. `components/scheduler/scheduler.c`
11. `.trellis/spec/firmware/i2c-display-conventions.md`

## What Changed

The old `pose_device.c` only probed MPU6050 address `0x68`. It did not wake the
chip or read sensor registers.

Now:

- `pose_init()` attaches MPU6050 to the shared I2C0 bus with
  `i2c_master_bus_add_device()`.
- `pose_init()` wakes the MPU6050 and configures:
  - accelerometer: `+/-2g`
  - gyroscope: `+/-250 deg/s`
- `pose_read_all()` reads 14 bytes from `ACCEL_XOUT_H` in one transaction and
  decodes 6-axis raw data.
- `task_pose()` runs every 50 ms, calculates pitch/roll from accelerometer
  values with `atan2f()`, sets yaw to `0`, and sends `pose_data_t` to
  `ctx->qhPoseDisplay`.
- `task_display()` consumes `ctx->qhPoseDisplay` without blocking forever and
  displays pitch, roll, yaw, and a counter on the OLED.

## Core Data Flow

```text
app_main()
  -> vSchedInit()
     -> i2c_bus_init()
        -> creates shared I2C0 bus once
     -> taskTable[] pfnInit callbacks
        -> display_init()
           -> uses shared bus for SSD1309 OLED panel IO
        -> pose_init()
           -> i2c_bus_get_handle()
           -> i2c_master_bus_add_device(..., MPU6050_I2C_ADDR, ...)
           -> write PWR_MGMT_1 = 0x00
           -> write ACCEL_CONFIG = 0x00
           -> write GYRO_CONFIG = 0x00
  -> vSchedStart()
     -> task_pose()
        -> pose_read_all()
        -> pitch/roll calculation
        -> xQueueSend(ctx->qhPoseDisplay, ...)
     -> task_display()
        -> xQueueReceive(ctx->qhPoseDisplay, ...)
        -> display_printf(...)
```

## Important I2C Rule

ESP-IDF v5 has two different I2C handle types:

```c
i2c_master_bus_handle_t bus_handle;
i2c_master_dev_handle_t device_handle;
```

Use them like this:

```text
bus handle    -> owns physical I2C0 bus
device handle -> talks to one slave device on that bus
```

The key gotcha:

- `i2c_bus_get_handle()` returns a bus handle.
- `i2c_master_bus_add_device()` converts that bus handle + slave address into a
  device handle.
- `i2c_master_transmit()` and `i2c_master_transmit_receive()` require the
  device handle, not the bus handle.

In this implementation:

```c
static i2c_master_dev_handle_t s_mpu6050_dev;
```

is the device handle used for every MPU6050 register transaction.

## Pose Device API

File: `components/pose/include/pose_device.h`

Public API:

```c
typedef struct {
    int16_t accel_x;
    int16_t accel_y;
    int16_t accel_z;
    int16_t gyro_x;
    int16_t gyro_y;
    int16_t gyro_z;
} pose_raw_data_t;

void pose_init(void);
esp_err_t pose_read_all(pose_raw_data_t *raw);
```

`pose_data_t` intentionally remains in `main/config.h` for this task, because
the current scheduler queue framework already uses it in `queueTable[]`.

## MPU6050 Register Setup

File: `components/pose/pose_device.c`

Important register constants:

```c
#define MPU6050_REG_ACCEL_XOUT_H 0x3B
#define MPU6050_REG_PWR_MGMT_1   0x6B
#define MPU6050_REG_GYRO_CONFIG  0x1B
#define MPU6050_REG_ACCEL_CONFIG 0x1C
```

Initialization writes:

```c
PWR_MGMT_1   = 0x00  // wake chip from sleep
ACCEL_CONFIG = 0x00  // +/-2g
GYRO_CONFIG  = 0x00  // +/-250 deg/s
```

Teaching point: MPU6050 powers up in sleep mode, so a successful I2C probe is
not enough. The chip must be woken before useful sensor reads.

## 14-Byte Read Layout

`pose_read_all()` starts at register `0x3B` and reads 14 bytes:

```text
0x3B ACCEL_XOUT_H
0x3C ACCEL_XOUT_L
0x3D ACCEL_YOUT_H
0x3E ACCEL_YOUT_L
0x3F ACCEL_ZOUT_H
0x40 ACCEL_ZOUT_L
0x41 TEMP_OUT_H
0x42 TEMP_OUT_L
0x43 GYRO_XOUT_H
0x44 GYRO_XOUT_L
0x45 GYRO_YOUT_H
0x46 GYRO_YOUT_L
0x47 GYRO_ZOUT_H
0x48 GYRO_ZOUT_L
```

This task ignores temperature bytes but still reads them because the MPU6050
data block is contiguous.

Raw values are big-endian pairs:

```c
return (int16_t)((uint16_t)buf[0] << 8 | buf[1]);
```

## Pose App Calculation

File: `main/app/pose_app.c`

Main loop:

```text
every 50 ms:
  pose_read_all(&raw)
  if success:
    pitch = atan2f(-accel_x, sqrtf(accel_y^2 + accel_z^2)) * 57.2957795
    roll  = atan2f(accel_y, accel_z) * 57.2957795
    yaw   = 0
    xQueueSend(ctx->qhPoseDisplay, &pose, 0)
  else:
    ESP_LOGW(...)
```

Teaching points:

- Pitch/roll are accelerometer-only MVP calculations.
- Gyro raw data is read but not integrated yet.
- Yaw is set to `0.0f` because MPU6050 alone has no absolute yaw reference.
- Queue send timeout is `0`, so pose task does not block if display falls
  behind.

## Display App Output

File: `main/app/display_app.c`

The OLED uses 8 lines in portrait mode. This task uses:

```text
line 0: SmartKB
line 1: MPU6050
line 2: P:<pitch>
line 3: R:<roll>
line 4: Y:<yaw>
line 7: C:<counter>
```

`task_display()` drains all pending pose messages and keeps only the latest
sample:

```c
while (xQueueReceive(ctx->qhPoseDisplay, &pose, 0) == pdPASS) {
    pose_valid = true;
}
```

Teaching point: the display is a slower consumer than the pose producer. It
should show the latest state, not get stuck rendering stale samples.

## How To Use / Hardware Test

1. Build firmware:

   ```powershell
   $env:IDF_TOOLS_PATH='C:\Espressif'
   $env:IDF_PYTHON_ENV_PATH='C:\Espressif\tools\python\v5.5.4\venv'
   $env:IDF_PYTHON_CHECK_CONSTRAINTS='0'
   $env:IDF_CCACHE_ENABLE='0'
   $script = C:\Espressif\tools\python\v5.5.4\venv\Scripts\python.exe D:\ESP-IDF-V5.5.4\v5.5.4\esp-idf\tools\activate.py --export | Select-Object -First 1
   powershell -ExecutionPolicy Bypass -NoProfile -Command ". '$script'; cd 'D:\a_colleage\smatrkeyboard'; `$env:IDF_CCACHE_ENABLE='0'; idf.py build"
   ```

2. Flash using the command printed by `idf.py build`, for example:

   ```powershell
   idf.py -p PORT flash monitor
   ```

3. Expected boot behavior:

   - I2C0 initializes on GPIO9/GPIO8.
   - SSD1309 OLED initializes.
   - MPU6050 init logs address `0x68`, `+/-2g`, `+/-250dps`.
   - OLED shows `SmartKB`, `MPU6050`, then live `P`, `R`, `Y`, and counter
     lines.

4. Move the board:

   - Tilt forward/backward: pitch should change.
   - Tilt left/right: roll should change.
   - Yaw remains `0.0`.

## Verification Already Run

`git diff --check` passed.

`idf.py build` passed with `IDF_CCACHE_ENABLE=0` and generated:

```text
build/smartkb.bin
```

Expected non-fatal environment warnings:

- ESP-IDF install directory `dubious ownership`
- component registry connectivity warning in offline/sandboxed environment
- Git global ignore permission warning

## What To Teach / Review With User

Suggested teaching order:

1. Review the shared I2C0 bus contract from the previous OLED task.
2. Explain why ESP-IDF v5 needs `i2c_master_bus_add_device()` before
   transmit/receive.
3. Walk through `pose_init()` register writes:
   - wake chip
   - set accelerometer range
   - set gyro range
4. Walk through the 14-byte register read and big-endian `int16_t` decoding.
5. Explain why temperature bytes are skipped but still read.
6. Explain the accelerometer-only pitch/roll formulas.
7. Explain why yaw is `0` for now.
8. Show how `xQueueSend()` connects pose task to display task.
9. Show why display drains the queue and renders only the latest sample.
10. Point out future upgrades: calibration, low-pass filter, gyro integration,
    complementary filter, axis sign correction after hardware testing.

## Open Follow-Ups

- Hardware-test axis signs. If pitch/roll move in the opposite direction, adjust
  formulas in `pose_from_raw()`.
- Hardware-test OLED line readability; display strings are kept within 8
  characters because portrait text is 8 chars per line.
- Add accelerometer calibration if the resting pitch/roll are not close to 0.
- Add filtering if the display jitters.
- Add gyro integration or complementary filtering in a later task if smoother
  motion is needed.

