# Claude Code Handoff 02 — OLED Display Improvement (Portrait + Printf)

## Purpose

This is the second handoff from hapever (via Claude/三月) to Codex.
The I2C shared bus and basic SSD1309 init from handoff-01 are working.
This handoff covers two display-layer improvements only — no I2C bus, scheduler,
or pose changes needed.

## Current State (baseline)

Task: `.trellis/tasks/06-16-i2c0-shared-bus-ssd1309`
Status: implemented, built, committed.

Current display API (`components/display/include/display_device.h`):

```c
void display_init(void);
esp_err_t display_draw_char(uint8_t x, uint8_t y, char ch);
esp_err_t display_draw_text(uint8_t x, uint8_t y, const char *text);
esp_err_t display_print_line(uint8_t line, const char *text);
```

Current display constants (`components/display/display_device.c:12-13`):

```c
#define DISPLAY_WIDTH  128
#define DISPLAY_HEIGHT 64
```

Current mirror settings (`components/display/display_device.c:75-76`):

```c
esp_lcd_panel_invert_color(s_oled_panel, true);
esp_lcd_panel_mirror(s_oled_panel, true, true);
```

Current line count: `64 / 24 = 2` lines (landscape).

Current font: 16×24 pixels, 95 printable ASCII glyphs, row-major `uint16_t[95][24]`.

## Requirement 1: Portrait (Vertical) Display Orientation

The OLED module is physically mounted in **portrait / vertical** orientation
(竖屏). The display must be correctly flipped so text reads upright.

### What to change

1. **Swap width/height macros** in `display_device.c`:

   ```c
   #define DISPLAY_WIDTH  64
   #define DISPLAY_HEIGHT 128
   ```

   Note: this is a logical swap for the drawing code. The SSD1309 hardware
   is still addressed as 128 columns × 64 rows (8 pages) internally, but
   because the module is physically rotated 90°, our drawing code treats
   the short edge as width and the long edge as height.

2. **Adjust mirror parameters** in `display_init()`:

   The current `esp_lcd_panel_mirror(s_oled_panel, true, true)` gives
   horizontal + vertical mirror. After physical rotation, the mirror
   combination must ensure text reads top-to-bottom, left-to-right.

   The final values must be hardware-verified. As a starting point, try
   all 4 combinations and choose the one that produces upright text:

   ```c
   // Candidate A: mirror(true, true)
   // Candidate B: mirror(false, true)
   // Candidate C: mirror(true, false)
   // Candidate D: mirror(false, false)
   ```

   **Constraint**: you cannot hardware-test from this environment. Pick the
   most likely combination based on SSD1309 segment/COM remap behavior under
   90° rotation, but add a `// TODO: hardware-verify mirror values` comment.
   Document which combination was chosen and why.

3. **Update `DISPLAY_LINE_COUNT`** — automatically recalculated from the
   macro change: `128 / 24 = 5` lines (line 0–4). The bottom 8 pixels
   (128 - 5×24 = 8) are unused.

4. **Update boundary checks** in `display_draw_char()` — the existing checks
   use `DISPLAY_WIDTH` and `DISPLAY_HEIGHT` macros, so they auto-adjust.
   Verify that `x + 16 <= 64` and `y + 24 <= 128` correctly reject
   out-of-bounds draws.

5. **Chars per line**: `64 / 16 = 4` chars in portrait mode.
   `display_draw_text()` already handles overflow by stopping at the right
   edge (truncation, not wrap). This is acceptable — document the behavior.

### Files affected

- `components/display/display_device.c` (macros + mirror values)
- `components/display/include/display_device.h` (no signature change needed)
- No changes to `display_font.c` / `display_font.h`.

## Requirement 2: Printf-Style Display Function

Add a single function that combines `printf`-style formatting with line-based
display output — matching the STM32 reference pattern below.

### STM32 Reference Code

File: `D:\keil5project\STM32_Test\test_02\APP\lcd_app.c`

```c
void LcdSprintf(uint8_t Line, char *format, ...)
{
    char String[21];
    va_list arg;
    va_start(arg, format);
    vsprintf(String, format, arg);
    va_end(arg);
    LCD_DisplayStringLine(Line, (u8*)String);
}

void lcd_proc()
{
    LcdSprintf(Line0, "test_02");
    LcdSprintf(Line1, "count:%d", count);
    LcdSprintf(Line2, "ADC1:%.2f", adc_value[1]);
    LcdSprintf(Line3, "ADC2:%.2f", adc_value[0]);
    count++;
}
```

Key design points from the reference:

- One call = one line of formatted text on screen.
- `Line` is a logical line number (Line0, Line1, ...).
- The function internally formats with `vsprintf` then calls the
  line-display primitive.
- Caller doesn't need a separate buffer or `sprintf` step.

### What to implement

**New function** in `display_device.h` / `display_device.c`:

```c
esp_err_t display_printf(uint8_t line, const char *format, ...)
    __attribute__((format(printf, 2, 3)));
```

Breaking this down:

| Part | Meaning |
|---|---|
| `esp_err_t` | Return error code (same convention as other display functions) |
| `uint8_t line` | Logical line number (0-based, 0–4 in portrait) |
| `const char *format, ...` | printf-style format string + variadic args |
| `__attribute__((format(printf, 2, 3)))` | GCC attribute — compiler checks format string against args at compile time. Parameter 2 = format string position, 3 = first variadic arg position. |

### Implementation requirements

1. **Use `vsnprintf` — NOT `vsprintf`**:

   ```c
   // STM32 reference uses vsprintf — UNSAFE (no buffer size limit)
   // vsprintf(String, format, arg);   // ❌ buffer overflow risk

   // SmartKB must use vsnprintf — SAFE
   char buf[128];
   vsnprintf(buf, sizeof(buf), format, arg);  // ✅ bounded
   ```

   Reasoning: `vsprintf` writes without bounds checking. If a format string
   produces > buffer size output, it silently corrupts the stack. `vsnprintf`
   truncates at `sizeof(buf) - 1` and always null-terminates.

2. **Buffer size**: 128 bytes. In portrait mode a line fits 4 chars of
   16-pixel font, so 128 bytes is generous and handles format expansions.
   If the formatted string exceeds 128, it's truncated (safe).

3. **Integration with existing API**: `display_printf()` should call
   `display_print_line(line, buf)` internally — reusing the existing
   line → coordinate mapping logic. The call chain:

   ```
   display_printf(line, "count:%d", 42)
     → vsnprintf(buf, 128, "count:%d", 42)   → buf = "count:42"
     → display_print_line(line, buf)
       → display_draw_text(0, line * 24, buf)
         → while(*text) display_draw_char(x, y, *text)
           → font_to_page_bitmap() → esp_lcd_panel_draw_bitmap()
   ```

4. **Return value**: forward the error from `display_print_line()`:
   - `ESP_OK` on success
   - `ESP_ERR_INVALID_ARG` if line number out of range
   - `ESP_ERR_INVALID_STATE` if panel not initialized

5. **No dynamic memory**: `buf[128]` is a stack-allocated local variable.
   No `malloc`, no heap pressure — important for embedded.

### Files affected

- `components/display/include/display_device.h` — add `display_printf` declaration
- `components/display/display_device.c` — add `display_printf` implementation + `<stdarg.h>` include

### Example usage (for callers)

```c
// In pose_app.c, display_app.c, wifi_app.c, etc.:
#include "display_device.h"

void task_pose(void *pvParameters)
{
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    while (1) {
        display_printf(0, "pose");              // line 0: static text
        display_printf(1, "P:%.1f", pitch);      // line 1: pitch angle
        display_printf(2, "R:%.1f", roll);       // line 2: roll angle
        display_printf(3, "Y:%.1f", yaw);        // line 3: yaw angle
        display_printf(4, "cnt:%d", count);      // line 4: counter
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}
```

This is the exact UX pattern from the STM32 reference.

## Summary of All Changes

| File | Change | Why |
|---|---|---|
| `display_device.c` | Swap DISPLAY_WIDTH/DISPLAY_HEIGHT to 64/128 | Portrait orientation |
| `display_device.c` | Adjust `esp_lcd_panel_mirror()` values | Correct orientation for vertical mount |
| `display_device.c` | Add `#include <stdarg.h>` | Required for `va_list` / `va_start` / `va_end` |
| `display_device.c` | Add `display_printf()` implementation | Printf-style convenience API |
| `display_device.h` | Add `display_printf()` declaration | Public API |
| None else | — | Font data, CMake, I2C, scheduler unchanged |

## What Must NOT Change

- `components/i2c/` — no I2C bus changes
- `components/scheduler/` — no init order changes
- `components/pose/` — no pose changes
- `components/display/display_font.c` / `display_font.h` — font data unchanged
- `main/idf_component.yml` — no new dependencies
- `components/display/CMakeLists.txt` — no new REQUIRES entries
- `font_to_page_bitmap()` logic — the row-major to page-major conversion stays
- `display_init()` sequence other than mirror params — SSD1309 init sequence stays

## Verification

- `idf.py build` must pass with zero errors.
- `git diff --check` must pass.
- Search for `vsprintf` — must NOT appear in the codebase (only `vsnprintf`).
- Search for `__attribute__((format(printf` — must appear on `display_printf` declaration.
- `display_draw_char` / `display_draw_text` / `display_print_line` signatures unchanged.

## Open Follow-Ups (for hardware test)

- Power on the OLED and verify text reads upright in portrait orientation.
- If upside-down or mirrored, flip `esp_lcd_panel_mirror()` arguments.
- If characters appear horizontally reversed, review `row_mask` bit order
  in `font_to_page_bitmap()` — column bit reversal may be needed for portrait.
