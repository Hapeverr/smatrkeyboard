# RGB LED Conventions

> SmartKB WS2812B RGB LED contract for single-wire color output and app-layer
> lighting commands.

---

## 1. Scope / Trigger

Use this spec before editing:

- `components/rgb/`
- `main/app/rgb_app.*`
- scheduler queue wiring for RGB commands
- future keyboard / WiFi / pose / AI code that wants visual status effects

The RGB LED is a reusable visual feedback primitive. It should stay off at boot
unless a producer explicitly sends a command or calls the low-level device API.

---

## 2. Signatures

Device-layer API in `components/rgb/include/rgb_device.h`:

```c
void rgb_init(void);
esp_err_t rgb_set_brightness(uint8_t brightness);
uint8_t rgb_get_brightness(void);
esp_err_t rgb_set_color(rgb_color_t color);
esp_err_t rgb_set_rgb(uint8_t red, uint8_t green, uint8_t blue);
esp_err_t rgb_set_hsv(uint16_t hue, uint8_t saturation, uint8_t value);
esp_err_t rgb_off(void);
```

Device helpers:

```c
rgb_color_t rgb_make_color(uint8_t red, uint8_t green, uint8_t blue);
rgb_color_t rgb_color_from_hsv(uint16_t hue, uint8_t saturation, uint8_t value);
rgb_command_t rgb_make_off(void);
rgb_command_t rgb_make_solid(rgb_color_t color, uint8_t brightness);
rgb_command_t rgb_make_blink(rgb_color_t color, uint8_t brightness,
                             uint32_t period_ms, uint32_t duration_ms);
rgb_command_t rgb_make_breath(rgb_color_t color, uint8_t brightness,
                              uint32_t period_ms, uint32_t duration_ms);
```

Command payload:

```c
typedef enum {
    RGB_EFFECT_OFF = 0,
    RGB_EFFECT_SOLID,
    RGB_EFFECT_BLINK,
    RGB_EFFECT_BREATH,
} rgb_effect_t;

typedef struct {
    rgb_effect_t effect;
    rgb_color_t color;
    uint8_t brightness;
    uint32_t period_ms;
    uint32_t duration_ms;
} rgb_command_t;
```

App-layer helper in `main/app/rgb_app.h`:

```c
bool rgb_send_command(QueueHandle_t qhRgbCommand,
                      const rgb_command_t *cmd,
                      TickType_t ticks_to_wait);
```

Scheduler context:

```c
ctx->qhRgbCommand
```

---

## 3. Contracts

Hardware contract:

- The onboard RGB LED is WS2812B-compatible.
- ESP32-S3 `IO47` is the single data signal.
- `RGB_GPIO` must be the single source of truth for the pin in `main/config.h`.
- WS2812B output is timing-sensitive and should use the `espressif/led_strip`
  RMT backend instead of bit-banged GPIO.

Software contract:

- `components/rgb/` owns `led_strip` hardware operations and HSV/RGB color
  conversion helpers.
- `main/app/rgb_app.c` owns FreeRTOS queue receive, command state, and effect
  timing.
- Other app tasks must not call `led_strip_*` APIs directly.
- Producer tasks send `rgb_command_t` to `ctx->qhRgbCommand`.
- The RGB task polls the queue with `RGB_TASK_TICK_MS`, so blink/breath effects
  remain responsive to newer commands.
- A command with `duration_ms == 0` means the effect runs until another command
  replaces it.
- A command with `period_ms == 0` uses `RGB_DEFAULT_EFFECT_PERIOD_MS`.

---

## 4. Validation & Error Matrix

| Condition | Behavior |
|---|---|
| `rgb_send_command(NULL, cmd, ticks)` | Return `false`; do not crash |
| `rgb_send_command(qh, NULL, ticks)` | Return `false`; do not crash |
| Queue full before timeout | Return `false`; producer may drop visual feedback |
| `rgb_set_color()` before `rgb_init()` | Return `ESP_ERR_INVALID_STATE` |
| `rgb_off()` before `rgb_init()` | Return `ESP_ERR_INVALID_STATE` |
| `period_ms == 0` for blink/breath | Use `RGB_DEFAULT_EFFECT_PERIOD_MS` |
| `duration_ms == 0` | Run effect until superseded |
| Unknown `rgb_effect_t` | Log warning, turn LED off, stop active effect |
| `led_strip` API returns error | Log error and return `esp_err_t` |

---

## 5. Good / Base / Bad Cases

Good: future WiFi code sends a temporary blue blink without touching RMT:

```c
rgb_command_t cmd = rgb_make_blink(rgb_make_color(0, 0, 255), 32, 500, 3000);
(void)rgb_send_command(ctx->qhRgbCommand, &cmd, 0);
```

Base: direct hardware smoke test from a controlled app path:

```c
(void)rgb_set_brightness(32);
(void)rgb_set_rgb(255, 0, 0);
vTaskDelay(pdMS_TO_TICKS(500));
(void)rgb_off();
```

Bad: calling the LED strip driver from an unrelated app task:

```c
// Don't do this in wifi_app.c or keyboard_app.c.
led_strip_set_pixel(strip, 0, 0, 255, 0);
```

Why: this bypasses the RGB task owner and can conflict with an active blink or
breath effect.

---

## 6. Tests Required

Required checks after RGB changes:

- `git diff --check`
- `idf.py build`
- Verify scheduler queue wiring is synchronized across:
  - `main/config.h`
  - `components/scheduler/scheduler.c`
  - `main/task_table.c`
- Search for accidental direct LED strip usage outside `components/rgb/`:

```bash
rg "led_strip_" main components
```

Hardware check when a board is available:

- Confirm boot leaves the RGB LED off.
- Send a red `rgb_make_solid()` command through `ctx->qhRgbCommand`.
- Send a blue `rgb_make_blink()` command and verify it can be replaced by a
  later command.
- Send a green `rgb_make_breath()` command and verify brightness ramps.

---

## 7. Wrong vs Correct

### Wrong

Hardcoding IO47 or calling `led_strip` directly from an app producer:

```c
// wifi_app.c
led_strip_set_pixel(strip, 0, 0, 0, 255);
```

### Correct

Keep WS2812B output in the device layer and communicate through the RGB command
queue:

```c
// wifi_app.c or future AI status task
rgb_command_t cmd = rgb_make_solid(rgb_make_color(0, 0, 255), 32);
(void)rgb_send_command(ctx->qhRgbCommand, &cmd, 0);
```
