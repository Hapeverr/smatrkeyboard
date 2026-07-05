# Keyboard Local Experience Conventions

> SmartKB keyboard-layer contracts for Fn actions, local stats, OLED keyboard
> status, and event fan-out.

---

## 1. Scope / Trigger

Use this spec before editing:

- `main/app/keyboard_app.c`
- `main/app/hid_app.c`
- `main/app/keymap.h`
- `main/app/display_app.c`
- `main/app/stats_app.c`
- `components/stats/`
- future macro, layer, key feedback, or keyboard-local status code

---

## 2. Signatures

Keyboard scan events come from the device layer:

```c
typedef struct {
    uint8_t row;
    uint8_t col;
    bool pressed;
} keyboard_event_t;
```

Keymap lookup:

```c
smartkb_key_t keymap_get(uint8_t row, uint8_t col);
const char *keycode_name(uint8_t keycode);
const char *smartkb_key_name(smartkb_key_t key);
```

Stats snapshot API:

```c
typedef struct {
    char last_key[8];
    uint32_t session_presses;
    uint32_t total_presses;
    uint16_t wpm;
    bool has_key;
} stats_snapshot_t;

void stats_record_key_press(const char *key_name, uint32_t now_ms);
void stats_get_snapshot(stats_snapshot_t *snapshot);
esp_err_t stats_persist(void);
```

Queue context:

```c
ctx->qhKeyboardHid;
ctx->qhKeyboardStats;
ctx->qhKeyboardDisplay;
ctx->qhRgbCommand;
ctx->qhAiTranslate;       // ai_request_t 鈥?translation requests
ctx->qhCfgCommand;        // cfg_command_t 鈥?NVS config writes
```

---

## 3. Contracts

- `task_keyboard()` is the only producer of raw keyboard scan events.
- Keyboard fan-out must be non-blocking. HID is the primary path; stats and
  display are best-effort side channels.
- A full stats or display queue must never stall matrix scanning or HID output.
- `KEYBOARD_ROW_SETTLE_US` is only for GPIO row/column electrical settle after
  driving a row. Keep it in the tens-of-microseconds range; debounce belongs to
  the FreeRTOS scan interval (`KEYBOARD_SCAN_MS`), not to a long busy wait inside
  `keyboard_scan()`.
- `KC_FN` never emits a HID key by itself.
- Fn-layer behavior belongs in `main/app/hid_app.c`, where the pressed matrix is
  available and HID reports are built.
- Fn actions that control local peripherals must use existing app queues such as
  `ctx->qhRgbCommand`; they must not call low-level hardware APIs directly.
- Fn action callbacks run on the HID task path. They must not perform slow
  hardware I/O such as OLED/I2C drawing or TinyUSB CDC writes directly; set
  state or enqueue/request work for the owning app task instead.
- Future macro actions should extend the same Fn/action dispatch path instead
  of adding a second hidden key-processing path.
- OLED is keyboard-first: stable lines show WiFi plus keyboard status. Pose data
  should only temporarily override lines when posture is abnormal.
- Display strings should fit the 8-character portrait OLED line budget.
- Stats record press events only; release events do not increment counts.
- Stats task sends `STATE:KEY:<key>` over CDC for pressed keys so the PC App can
  update the WebUI heatmap. Skip empty/unmapped `"--"` keys and keep NVS
  persistence coarse-grained.
- NVS persistence should be coarse-grained, not on every key press.

---

## 4. Validation & Error Matrix

| Condition | Expected behavior |
|---|---|
| `ctx->qhKeyboardHid == NULL` | Drop HID send attempt; keep scan loop running |
| `ctx->qhKeyboardStats == NULL` | Skip stats send/consume; keep scan loop running |
| `ctx->qhKeyboardDisplay == NULL` | Skip display send/consume; keep scan loop running |
| stats/display queue full | Drop that side-channel event without blocking |
| HID queue full | Drop this event; next scan/event naturally retries state changes |
| `KC_FN` pressed alone | No HID keycode is emitted |
| Fn action has no HID key | Run local action and emit no host key |
| Fn action needs CDC or OLED feedback | Set state/request work; CDC/display tasks perform the actual I/O |
| future macro action unimplemented | Log or no-op safely; do not corrupt HID report |
| `stats_get_snapshot(NULL)` | Return without crashing |
| NVS write fails | Log warning in app layer; keep stats in RAM |

---

## 5. Good / Base / Bad Cases

Good: keyboard events are fanned out without blocking:

```c
(void)xQueueSend(ctx->qhKeyboardHid, &event, 0);
(void)xQueueSend(ctx->qhKeyboardStats, &event, 0);
(void)xQueueSend(ctx->qhKeyboardDisplay, &event, 0);
```

Base: a Fn action sends RGB feedback through the RGB command queue:

```c
rgb_command_t cmd = rgb_make_solid(rgb_make_color(0, 0, 255), 32);
(void)rgb_send_command(ctx->qhRgbCommand, &cmd, 0);
```

Bad: a keyboard or HID task directly calls LED strip APIs:

```c
led_strip_set_pixel(strip, 0, 0, 0, 255);
```

Bad: a stats path writes NVS on every key press. This adds latency and flash
wear to a high-frequency path.

Good: stats can report a compact key event to the PC App without blocking the
keyboard scan path:

```c
cdc_write_string("STATE:KEY:Spc\n");
```

---

## 6. Tests Required

- `git diff --check`
- `idf.py build`
- Verify `KEYBOARD_ROW_SETTLE_US` stays short enough that `keyboard_scan()` does
  not starve the task watchdog.
- Search for `led_strip_`; usage outside `components/rgb/` is forbidden.
- Verify keyboard queue fan-out uses zero wait ticks.
- Verify `STATE:KEY:<key>` reaches the PC App heatmap without writing the config
  file on every key press.
- Verify display status strings remain at or under the 8-character OLED line
  budget after formatting/truncation.
- Verify Fn action bindings either emit a HID key or run a local action, not an
  unintended base-layer key.
- Verify Fn callbacks do not call `display_printf()`, `display_print_line()`,
  or `cdc_write_string()` directly.

---

## 8. VibeCoding Prompt Shortcuts (Fn+9 / Fn+0 / Fn+F10)

> Trigger: competition-stage VibeCoding assist uses three customizable prompt
> shortcuts. The PC App owns prompt text and persistence; firmware only sends a
> CDC slot request.

### Fn Action Bindings

```c
// fn_actions.c 鈥?callback table
{1, 9,  {KC_NO, 0}, fn_action_prompt1},  // Fn+9  -> PROMPT:1
{1, 10, {KC_NO, 0}, fn_action_prompt2},  // Fn+0  -> PROMPT:2
{0, 10, {KC_NO, 0}, fn_action_prompt3},  // Fn+F10 -> PROMPT:3
```

### Contract

- Prompt actions must stay in the existing Fn/action dispatch path.
- Prompt bindings emit no host HID key (`KC_NO`) and do not auto-press Enter.
- Firmware sends only `PROMPT:1\n`, `PROMPT:2\n`, or `PROMPT:3\n` through CDC.
- Long or non-ASCII prompt text belongs in the PC App configuration, not in
  firmware HID typing code.

---

## 9. Clipboard AI Shortcuts (Fn+T / Fn+C / Fn+A / Fn+Q)

> Trigger: Fn+T translates clipboard text, Fn+C explains clipboard code,
> Fn+A summarizes clipboard text, and Fn+Q starts clipboard AI chat.

### Fn Action Bindings

```c
// fn_actions.c callback table
{KC_FN, KC_T, fn_action_translate_mode},  // clipboard translate
{KC_FN, KC_C, fn_action_explain_code},    // clipboard code explain
{KC_FN, KC_A, fn_action_summarize_text},  // clipboard text summary
{KC_FN, KC_Q, fn_action_ai_chat},         // clipboard AI chat
```

### Clipboard AI State

```
IDLE -> [Fn+T/Fn+C/Fn+A/Fn+Q] -> AI:run -> ai_run_action()
     -> AI:ok / AI:err -> IDLE
     -> busy trigger ignored while AI:run
```

- Fn+T/Fn+C/Fn+A/Fn+Q request the PC clipboard with CDC `CLIP`.
- A second AI shortcut trigger while AI is busy is ignored.
- AI shortcut callbacks only update AI busy state and request CDC work; the CDC
  task sends `CLIP`, and the display task renders OLED status.
- Fn+T uses `AI_ACTION_TRANSLATE`, Fn+C uses `AI_ACTION_EXPLAIN_CODE`, Fn+A uses
  `AI_ACTION_SUMMARIZE_TEXT`, and Fn+Q uses `AI_ACTION_CHAT`.
- Future AI shortcuts should call `cdc_app_send_clip_action(ctx, <action>)`
  from the same non-blocking Fn/action dispatch path, without reusing the
  VibeCoding prompt slots.
- OLED translation status uses short strings on line 0: `AI:run`, `AI:ok`,
  `AI:err`, `CB:emp`, `PC:Off`.
- Translation mode must not capture or block unrelated HID output.

### 鏂?Context 闃熷垪

```c
ctx->qhAiTranslate;       // ai_request_t {text[512], caller}
ctx->qhCfgCommand;        // cfg_command_t {nvs_key, nvs_value}
```

### Translation Output

Translation results are returned over CDC as `AI:<text>`.

- The PC App owns host clipboard writes and copies `<text>` to the system
  clipboard.
- Firmware must not type translated text through HID. The HID typing path is
  ASCII-oriented and would corrupt or skip Chinese/non-ASCII output.
- Firmware should keep `AI:<text>` single-line by replacing CR/LF in the result
  before writing the CDC line.

---

## 10. Wrong vs Correct

### Wrong: block the scan loop for side-channel feedback

```c
xQueueSend(ctx->qhKeyboardStats, &event, portMAX_DELAY);
```

### Correct: non-blocking best-effort fan-out

```c
(void)xQueueSend(ctx->qhKeyboardStats, &event, 0);
```

### Wrong: make Fn a real host key

```c
keycode[0] = KC_FN;
```

### Correct: treat Fn as a local layer/action modifier

```c
if (key.keycode == KC_FN) {
    continue;
}
```

### Wrong: type AI translation results from firmware

```c
hid_type_string(result);
```

### Correct: return AI translation results to the PC App clipboard path

```c
cdc_write_string("AI:");
cdc_write_string(result_single_line);
cdc_write_string("\n");
```

### Wrong: write OLED/CDC directly from an Fn callback

```c
static void fn_action_translate_mode(stSchedCtxTdf *ctx)
{
    display_printf(0, "AI:run");
    cdc_write_string("CLIP\n");
}
```

### Correct: keep Fn callback non-blocking

```c
static void fn_action_translate_mode(stSchedCtxTdf *ctx)
{
    if (translate_enter()) {
        cdc_app_send_clip(ctx);  // request only; task_cdc sends CLIP
    }
}
```
