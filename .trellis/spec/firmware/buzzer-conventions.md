# Buzzer Conventions

> SmartKB passive buzzer contract for LEDC PWM control and app-layer alarm commands.

---

## 1. Scope / Trigger

Use this spec before editing:

- `components/buzzer/`
- `main/app/buzzer_app.*`
- scheduler queue wiring for buzzer commands
- future pose / AI / posture alarm code that needs audible alerts

The buzzer is a reusable alarm primitive, not a keyboard click feature by
default. It should stay silent unless a producer explicitly sends a command or
calls the low-level device API.

---

## 2. Signatures

Device-layer API in `components/buzzer/include/buzzer_device.h`:

```c
void buzzer_init(void);
esp_err_t buzzer_start(uint32_t freq_hz, uint8_t duty_percent);
esp_err_t buzzer_stop(void);
buzzer_command_t buzzer_make_beep(uint32_t duration_ms);
```

Command payload:

```c
typedef struct {
    uint32_t freq_hz;
    uint32_t duration_ms;
    uint8_t duty_percent;
} buzzer_command_t;
```

App-layer helper in `main/app/buzzer_app.h`:

```c
bool buzzer_send_command(QueueHandle_t qhBuzzerCommand,
                         const buzzer_command_t *cmd,
                         TickType_t ticks_to_wait);
```

Scheduler context:

```c
ctx->qhBuzzerCommand
```

---

## 3. Contracts

Hardware contract from the schematic:

- ESP32-S3 `IO10` is the `BUZZER` signal.
- `BUZZER` drives an SS8050 NPN transistor through `R7 = 4.7k`.
- `R8 = 10k` pulls the base down.
- `BUZZER1` is powered from `VCC+3.3V` and marked `4kHz`.
- The transistor is a low-side switch: PWM high turns the buzzer on.

Software contract:

- `components/buzzer/` owns LEDC hardware operations.
- `main/app/buzzer_app.c` owns FreeRTOS queue receive and duration timing.
- Other app tasks must not call LEDC APIs directly.
- Producer tasks send `buzzer_command_t` to `ctx->qhBuzzerCommand`.
- The buzzer task blocks waiting for commands and does not play a startup beep.
- A command with `freq_hz == 0`, `duration_ms == 0`, or `duty_percent == 0`
  means stop / silence.

---

## 4. Validation & Error Matrix

| Condition | Behavior |
|---|---|
| `buzzer_send_command(NULL, cmd, ticks)` | Return `false`; do not crash |
| `buzzer_send_command(qh, NULL, ticks)` | Return `false`; do not crash |
| Queue full before timeout | Return `false`; producer may drop the alarm |
| `freq_hz == 0` | Stop PWM |
| `duration_ms == 0` | Stop PWM |
| `duty_percent == 0` | Stop PWM |
| `duty_percent > 100` | Clamp to 100 |
| LEDC API returns error | Log error and return `esp_err_t` |

---

## 5. Good / Base / Bad Cases

Good: future pose alarm sends a short 4 kHz beep without touching LEDC:

```c
buzzer_command_t cmd = buzzer_make_beep(150);
(void)buzzer_send_command(ctx->qhBuzzerCommand, &cmd, 0);
```

Base: direct hardware smoke test from a controlled app path:

```c
(void)buzzer_start(4000, 50);
vTaskDelay(pdMS_TO_TICKS(100));
(void)buzzer_stop();
```

Bad: tying every keypress to the buzzer by default:

```c
// Don't do this in keyboard_app.c by default.
buzzer_command_t cmd = buzzer_make_beep(25);
(void)buzzer_send_command(ctx->qhBuzzerCommand, &cmd, 0);
```

Why: default keypress audio is noisy and does not match the current product
intent. The buzzer is reserved for explicit alarms such as posture warnings.

---

## 6. Tests Required

Required checks after buzzer changes:

- `git diff --check`
- `idf.py build`
- Verify scheduler queue wiring is synchronized across:
  - `main/config.h`
  - `components/scheduler/scheduler.c`
  - `main/task_table.c`
- Search for accidental keypress coupling:

```bash
rg "buzzer_send_command|qhBuzzerCommand|buzzer_make_beep" main/app components
```

Hardware check when a board is available:

- Send `buzzer_make_beep(150)` through `ctx->qhBuzzerCommand`.
- Confirm a short audible beep.
- Confirm boot is silent when no command is sent.

---

## 7. Wrong vs Correct

### Wrong

Calling LEDC directly from a producer app task:

```c
// pose_app.c
ledc_set_duty(BUZZER_LEDC_MODE, BUZZER_LEDC_CH, duty);
```

### Correct

Keep LEDC in the device layer and communicate through the buzzer command queue:

```c
// pose_app.c or future AI alarm task
buzzer_command_t cmd = buzzer_make_beep(150);
(void)buzzer_send_command(ctx->qhBuzzerCommand, &cmd, 0);
```

