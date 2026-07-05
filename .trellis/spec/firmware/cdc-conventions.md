# CDC Protocol Layer Conventions

> SmartKB USB CDC serial protocol for PC App ↔ ESP32 real-time communication.

---

## 1. Scope / Trigger

Use this spec before editing:

- `components/cdc/`
- `main/app/cdc_app.*`
- `main/app/cfg_app.*`
- Any code that sends/receives CDC commands
- PC App serial communication code

---

## 2. Signatures

### CDC Device Layer (`components/cdc/include/cdc_device.h`)

```c
void cdc_init(void);
int  cdc_read_bytes(uint8_t *buf, int max_len);
void cdc_write_string(const char *str);
bool cdc_is_connected(void);
void cdc_notify_clip_sent(void);
int  cdc_clip_elapsed_ms(void);
```

### CDC App Task (`main/app/cdc_app.h`)

```c
void task_cdc(void *ctx);
void cdc_app_send_clip(stSchedCtxTdf *ctx);   // request; task_cdc sends CLIP
void cdc_app_send_prompt(stSchedCtxTdf *ctx, uint8_t slot);
```

### CFG App Task (`main/app/cfg_app.h`)

```c
void task_cfg(void *ctx);
```

### Protocol Format

```
CMD[:payload]\n
```

- `CMD`: uppercase ASCII, command identifier
- `payload`: optional, command-dependent
- `\n`: line terminator
- Max line: 512 bytes (line buffer)
- Unknown command response: `ERR:unknown:CMD\n`

---

## 3. Contracts

### Command Table

| Direction | Command | Payload | Route |
|-----------|---------|---------|-------|
| ESP32→PC | `CLIP` | — | PC reads clipboard |
| ESP32→PC | `PROMPT:n` | slot `1..3` | PC App pastes configured VibeCoding prompt |
| ESP32→PC | `STATE:<status>` | short status text, for example `WiFi:OK` | PC App updates status UI |
| ESP32→PC | `STATE:KEY:<key>` | key name from `smartkb_key_name()` | PC App increments WebUI heatmap count |
| ESP32→PC | `AI:begin` | start AI result stream | PC App clears pending AI result chunks |
| ESP32→PC | `AI:chunk:<text>` | one UTF-8-safe result chunk | PC App appends chunk without writing clipboard |
| ESP32→PC | `AI:end` | end AI result stream | PC App joins chunks and copies full result to clipboard |
| ESP32→PC | `AI:<text>` | legacy single-line AI result | PC App copies result to host clipboard |
| ESP32→PC | `AI:err:<reason>` | short error text | PC App logs failure; clipboard is not modified |
| PC→ESP32 | `OK:<text>` | Clipboard content | → qhAiTranslate |
| PC→ESP32 | `EMPTY` | — | OLED `CB:emp`; translation busy state cleared |
| PC→ESP32 | `ERR:<reason>` | Error description | OLED `AI:err`; translation busy state cleared |
| PC→ESP32 | `RGB:r,g,b` | 0-255 per channel | → qhRgbCommand |
| PC→ESP32 | `RGB:effect:solid\|breath\|blink\|off` | Effect name | → qhRgbCommand |
| PC→ESP32 | `RGB:bright:0~10` | Brightness level | → qhRgbCommand |
| PC→ESP32 | `CFG:key:sk-xxx` | API Key | → qhCfgCommand |
| PC→ESP32 | `CFG:endpoint:https://...` | API endpoint URL | → qhCfgCommand |
| PC→ESP32 | `CFG:wifi:ssid:<ssid>` | WiFi SSID | → qhCfgCommand, save NVS, debounced auto reboot |
| PC→ESP32 | `CFG:wifi:pwd:<password>` | WiFi password | → qhCfgCommand, save NVS, debounced auto reboot |
| PC→ESP32 | `REBOOT` | — | Firmware replies `BYE`, delays briefly, then calls `esp_restart()` |
| ESP32→PC | `BYE` | — | PC App may log the reboot acknowledgement |
| ESP32→PC | `ERR:unknown:CMD` | Unknown command | PC App log |

### Routing Architecture

```
TinyUSB CDC (hardware)
      ↓ tud_cdc_read()
cdc_device.c  (device layer — 无 FreeRTOS)
      ↑ cdc_read_bytes() / cdc_write_string()
cdc_app.c     (app task — 行解析 + 命令路由)
      ├── RGB:*  → ctx->qhRgbCommand
      ├── CFG:*  → ctx->qhCfgCommand
      ├── OK:*   → ctx->qhAiTranslate
      └── 超时   → ctx->qhWifiDisplay ("PC:Off")
```

### CLIP Request Ownership

`cdc_app_send_clip()` is callable from Fn callbacks, so it must stay
non-blocking. It sets a pending request flag only; `task_cdc()` performs the
actual `cdc_write_string("CLIP\n")`, timestamp update, and timeout tracking on
the CDC task path. Do not call TinyUSB/CDC write APIs directly from the HID/Fn
callback path.

### CDC Write Serialization

`cdc_write_string()` must serialize concurrent writers and loop on
`tud_cdc_write_available()` / `tud_cdc_write_flush()` until the complete string
is written or a short timeout expires. It must not treat a short
`tud_cdc_write()` return as a successful protocol send, because partial lines
can corrupt adjacent `STATE:*` and `AI:*` messages on the PC side.

### Board-Side AI Actions over CLIP

#### 1. Scope / Trigger

Use this contract when adding AI actions that still use selected host text but
must execute on the ESP32 rather than in the PC App.

#### 2. Signatures

```c
typedef enum {
    AI_ACTION_TRANSLATE = 0,
    AI_ACTION_EXPLAIN_CODE,
    AI_ACTION_SUMMARIZE_TEXT,
    AI_ACTION_CHAT,
} ai_action_t;

void cdc_app_send_clip(stSchedCtxTdf *ctx);
void cdc_app_send_clip_action(stSchedCtxTdf *ctx, ai_action_t action);
```

#### 3. Contracts

- `cdc_app_send_clip(ctx)` is the compatibility wrapper for
  `AI_ACTION_TRANSLATE`.
- `cdc_app_send_clip_action(ctx, action)` stores the requested board-side AI
  action in firmware, then asks the PC App for clipboard text with the same
  `CLIP\n` command. `AI_ACTION_CHAT` uses this same path and keeps its
  multi-turn history on the ESP32 side.
- The PC App remains a clipboard bridge: on `CLIP` it returns `OK:<text>`,
  `EMPTY`, or `ERR:<reason>`. It must not decide the AI action or call the AI
  service.
- When `OK:<text>` arrives, `cdc_app.c` enqueues
  `ai_request_t { action, text, caller }` to `ctx->qhAiTranslate`.
- `ai_app.c` calls the board-side AI client and returns successful output as
  `AI:begin`, one or more `AI:chunk:<text>` lines, then `AI:end`. It returns
  `AI:err:<reason>` on failure.
- The PC App must copy AI output to the host clipboard only after `AI:end`.
  Interleaved `STATE:*` lines remain status updates and must not be appended
  to the pending AI result.
- `AI_ACTION_SUMMARIZE_TEXT` must summarize the provided text literally. It
  must not ask clarifying questions or correct suspected typos; unclear input
  should still produce a compact summary of the available content.

#### 4. Validation & Error Matrix

| Condition | Behavior |
|---|---|
| Invalid `ai_action_t` | Fall back to `AI_ACTION_TRANSLATE` |
| `ctx->qhAiTranslate == NULL` | Drop request, set AI/OLED status error |
| AI queue full | Drop request, set AI/OLED status error |
| PC returns `EMPTY` | Do not enqueue AI request; show clipboard-empty status |
| PC returns `ERR:*` | Do not enqueue AI request; show AI error status |

#### 5. Good / Base / Bad Cases

Good: future shortcut callbacks select action but still leave CDC I/O to
`task_cdc()`:

```c
if (translate_enter()) {
    cdc_app_send_clip_action(ctx, AI_ACTION_EXPLAIN_CODE);
}
```

Base: existing translation shortcuts stay compatible:

```c
cdc_app_send_clip(ctx);  // AI_ACTION_TRANSLATE
```

Bad: PC App chooses or executes the AI action:

```python
# Don't do this: AI主体 must stay on the ESP32.
run_ai_action_on_pc(clipboard_text)
```

#### 6. Tests Required

- `Fn+T` enqueues `AI_ACTION_TRANSLATE`.
- `Fn+C` enqueues `AI_ACTION_EXPLAIN_CODE`, `Fn+A` enqueues
  `AI_ACTION_SUMMARIZE_TEXT`, and `Fn+Q` enqueues `AI_ACTION_CHAT`.
- AI shortcuts send `CLIP` first and enqueue the selected action only after
  `OK:<text>`.
- `EMPTY` and `ERR:*` never enqueue an AI request.
- PC App still only writes `AI:<result>` to the clipboard and does not call AI.

#### 7. Wrong vs Correct

Wrong:

```c
cdc_write_string("CLIP\n");  // direct CDC write from Fn callback
```

Correct:

```c
cdc_app_send_clip_action(ctx, AI_ACTION_SUMMARIZE_TEXT);
```

Correct for future chat shortcuts:

```c
cdc_app_send_clip_action(ctx, AI_ACTION_CHAT);
```

### Task / Queue Registration

```c
// task_table.c
{ TASK_IDX_CDC, task_cdc, "cdc", CDC_STACK, CDC_PRIO },
{ TASK_IDX_CFG, task_cfg, "cfg", CFG_STACK, CFG_PRIO },

// queue_table.c
{ SchedQueueCfgCommand, CFG_COMMAND_QSIZE, sizeof(cfg_command_t) },

// scheduler.c queueSlots[]
[SchedQueueCfgCommand] = &s_stCtx.qhCfgCommand,
```

### CFG NVS Contract

- Partition: `"smartkb"`
- Keys: `"api_key"`, `"api_endpoint"`, `"wifi_ssid"`, `"wifi_password"`
- On write success: reply `CFG:ok\n`
- On write failure: reply `CFG:err:reason\n`
- On successful `wifi_ssid` or `wifi_password` writes: reply `CFG:ok\n`, then
  schedule a short debounced `esp_restart()` so back-to-back SSID/password
  commands both commit before the WiFi driver reads NVS during boot.

### Port Detection Handshake

The PC App must not treat the first Espressif VID/PID serial port as SmartKB.
Debug UART adapters, `idf.py monitor`, or other ESP devices may share similar
enumeration metadata.

Handshake:

```text
PC App -> ESP32: PING
ESP32  -> PC App: PONG:SmartKB
```

Contracts:

- Firmware replies `PONG:SmartKB\n` to `PING\n` in `cdc_app.c`.
- `PING` is a CDC protocol command only; it must not route to RGB, CFG, AI, or
  other app queues.
- PC App may try an optional manual COM-port override first, but that port must
  still pass the same handshake.
- Busy, unavailable, or non-responsive candidate ports are closed/skipped and
  must not mark SmartKB connected.

---

## 4. Validation & Error Matrix

| Condition | Behavior |
|-----------|----------|
| `tud_cdc_read()` returns 0 | No data; task sleeps 10ms, keeps polling |
| Line exceeds 512 bytes | Silent overflow — bytes beyond 512 dropped |
| Unknown command | Reply `ERR:unknown:CMD\n` over CDC |
| CLIP sent, no response in 3s | OLED "PC:Off"; clip_pending cleared |
| Fn action requests clipboard translation | `cdc_app_send_clip()` only marks a pending request; no TinyUSB write on the HID task path |
| PC App receives `AI:begin` | Clear previous pending AI chunks and start a new result stream |
| PC App receives `AI:chunk:<text>` after `AI:begin` | Append `<text>` to the pending AI result |
| PC App receives `AI:end` after `AI:begin` | Join pending chunks and copy the full result into the host clipboard |
| PC App receives legacy `AI:<text>` | Copy `<text>` into the host clipboard; do not auto-paste |
| PC App receives `AI:err:<reason>` | Log/display the failure; do not modify clipboard |
| AI result exceeds one CDC line | Split into `AI:chunk:<text>` lines, each below the 512-byte CDC line limit and at a UTF-8 character boundary |
| `STATE:*` arrives during an AI stream | Process it as status only; do not append it to AI chunks |
| `tud_cdc_write()` writes only part of a string | Continue writing remaining bytes until complete or timeout |
| Multiple tasks write CDC at the same time | Device layer serializes writes so protocol lines cannot interleave |
| CDC disconnected (DTR deasserted) | cdc_is_connected() returns false; keep polling |
| `cdc_app_send_prompt()` slot outside `1..3` | Log warning; do not send a CDC line |
| PC App receives `PROMPT:n` with invalid slot | Ignore/log paste failure; do not send Enter |
| PC App is not running when prompt shortcut is pressed | Firmware sends `PROMPT:n`; no local HID fallback is attempted |
| `qhRgbCommand == NULL` | Drop RGB command; do not crash |
| `qhCfgCommand == NULL` | Drop CFG command; reply error over CDC |
| NVS write fails | Reply `CFG:err:<reason>\n`; do not retry |
| WiFi CFG NVS write succeeds | Reply `CFG:ok\n`; schedule short debounced soft reboot |
| Back-to-back WiFi SSID/password CFG commands | Both commands are committed before the debounced reboot |
| API CFG NVS write succeeds | Reply `CFG:ok\n`; do not reboot |
| PC App sends `PING` | Reply `PONG:SmartKB\n`; do not route to other queues |
| Candidate serial port is busy or unavailable | PC App skips it and keeps scanning |
| Candidate serial port does not reply `PONG:SmartKB` | PC App closes it and tries the next candidate |
| Manual PC App serial override is configured | Try it first, but still require `PONG:SmartKB` |
| PC App sends `REBOOT` | Reply `BYE\n`; short delay; soft reboot |
| WiFi status changes | Firmware sends `STATE:<status>\n`; PC App stores the payload as-is |
| Keyboard press reaches stats task | Firmware sends `STATE:KEY:<key>\n`; PC App normalizes the key label and increments heatmap count in memory |

---

## 5. Good / Base / Bad Cases

Good: CDC app routes commands through existing queues:

```c
rgb_command_t cmd = rgb_make_solid(rgb_make_color(r, g, b), 255);
(void)xQueueSend(ctx->qhRgbCommand, &cmd, 0);
```

Base: CDC device layer reads bytes without FreeRTOS:

```c
int cdc_read_bytes(uint8_t *buf, int max_len) {
    if (!g_cdc_ready) return 0;
    return tud_cdc_read(buf, max_len);
}
```

Bad: CDC app directly calls hardware APIs:

```c
led_strip_set_pixel(strip, 0, r, g, b);  // ❌ route through queue instead
```

Good: long or non-ASCII prompt text is owned by the PC App, while firmware
only sends a compact slot command:

```c
cdc_app_send_prompt(ctx, 1);  // writes "PROMPT:1\n"
```

Bad: firmware attempts to type long Chinese prompt text through HID. The
current HID typing helper is ASCII-oriented, so non-ASCII text must stay on the
PC App clipboard/paste path.

---

## 6. Tests Required

- `idf.py build` zero errors
- All command routes verified (RGB → qhRgbCommand, CFG → qhCfgCommand)
- CLIP timeout: 1s no response → OLED status update
- `AI:begin` + `AI:chunk:*` + `AI:end` from firmware → PC App clipboard becomes the joined chunk text
- `AI:err:<reason>` from firmware → PC App does not overwrite clipboard
- Unknown command → `ERR:unknown:XXX` response
- `PROMPT:1`, `PROMPT:2`, `PROMPT:3` emitted by Fn actions; PC App pastes the
  configured prompt without pressing Enter
- `STATE:KEY:Spc` from firmware increments the WebUI `Space` heatmap cell
- File line counts ≤400
- Device layer (cdc_device.c): zero FreeRTOS API calls
- Queue slot count matches across config.h / task_table.c / scheduler.c

---

### Port Detection Tests Required

- `PING` returns `PONG:SmartKB` over CDC.
- PC App skips unavailable or busy candidate ports without crashing.
- PC App closes candidate ports that do not return `PONG:SmartKB`.
- A configured manual COM-port override is tried first but still requires the
  handshake before connected state becomes true.

---

## 7. Wrong vs Correct

### Wrong: CDC task calls device API directly

```c
// ❌ app layer should not know about LED strip
led_strip_set_pixel(...);
```

### Correct: route through existing command queue

```c
// ✅ reuse existing RGB command path
rgb_command_t cmd = {...};
xQueueSend(ctx->qhRgbCommand, &cmd, 0);
```

### Wrong: no timeout for CLIP command

```c
// ❌ hangs forever if PC App is not running
while (!response_received) { vTaskDelay(10); }
```

### Correct: bounded wait with fallback

```c
// ✅ 1 second timeout, then OLED fallback
cdc_notify_clip_sent();
while (cdc_clip_elapsed_ms() < 1000 && !clip_done) { vTaskDelay(10); }
```

### Wrong: store long prompt text in firmware HID macros

```c
hid_type_string("long UTF-8 prompt text");
```

### Correct: send a prompt slot request to the PC App

```c
cdc_app_send_prompt(ctx, 1);
```

### Wrong: type translated text through HID

```c
hid_type_string(translated_text);
```

### Correct: return translated text to the PC clipboard path

```c
cdc_write_string("AI:");
cdc_write_string(translated_text_single_line);
cdc_write_string("\n");
```

### Wrong: identify SmartKB only by VID/PID

```python
if port.vid == ESP_VID and port.pid == ESP_PID:
    return port.device
```

### Correct: require the CDC handshake

```python
ser.write(b"PING\n")
assert read_line(ser) == "PONG:SmartKB"
```
