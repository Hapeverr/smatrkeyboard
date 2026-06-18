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
```

---

## 3. Contracts

- `task_keyboard()` is the only producer of raw keyboard scan events.
- Keyboard fan-out must be non-blocking. HID is the primary path; stats and
  display are best-effort side channels.
- A full stats or display queue must never stall matrix scanning or HID output.
- `KC_FN` never emits a HID key by itself.
- Fn-layer behavior belongs in `main/app/hid_app.c`, where the pressed matrix is
  available and HID reports are built.
- Fn actions that control local peripherals must use existing app queues such as
  `ctx->qhRgbCommand`; they must not call low-level hardware APIs directly.
- Future macro actions should extend the same Fn/action dispatch path instead
  of adding a second hidden key-processing path.
- OLED is keyboard-first: stable lines show WiFi plus keyboard status. Pose data
  should only temporarily override lines when posture is abnormal.
- Display strings should fit the 8-character portrait OLED line budget.
- Stats record press events only; release events do not increment counts.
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

---

## 6. Tests Required

- `git diff --check`
- `idf.py build`
- Search for `led_strip_`; usage outside `components/rgb/` is forbidden.
- Verify keyboard queue fan-out uses zero wait ticks.
- Verify display status strings remain at or under the 8-character OLED line
  budget after formatting/truncation.
- Verify Fn action bindings either emit a HID key or run a local action, not an
  unintended base-layer key.

---

## 7. Wrong vs Correct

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

