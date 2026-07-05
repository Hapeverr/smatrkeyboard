# WiFi Conventions

> SmartKB WiFi STA contract for network readiness and future IoT upload.

---

## 1. Scope / Trigger

Use this spec before editing:

- `components/wifi/`
- `main/app/wifi_app.*`
- WiFi-to-display status reporting
- future MQTT / HTTP / cloud upload code that waits for network readiness

WiFi is the IoT network access layer. MQTT, HTTP, cloud analysis, and AI
services must build on top of a stable WiFi state boundary instead of mixing
cloud policy into the base WiFi driver.

---

## 2. Signatures

Device-layer API in `components/wifi/include/wifi_device.h`:

```c
void wifi_init(void);

typedef enum {
    WIFI_DEVICE_IDLE = 0,
    WIFI_DEVICE_CONNECTING,
    WIFI_DEVICE_RETRYING,
    WIFI_DEVICE_ONLINE,
    WIFI_DEVICE_FAILED,
} wifi_device_status_t;

typedef struct {
    wifi_device_status_t status;
    bool got_ip;
    uint8_t retry_count;
    esp_ip4_addr_t ip;
} wifi_device_state_t;

wifi_device_state_t wifi_get_state(void);
const char *wifi_get_status_text(wifi_device_status_t status);
```

Project config in `main/config.h`:

```c
#define WIFI_SSID      "YOUR_SSID"
#define WIFI_PASSWORD  "YOUR_PASSWORD"
#define WIFI_MAX_RETRY 5
```

Runtime credential keys in NVS partition `"smartkb"`:

```text
wifi_ssid
wifi_password
```

App-layer display queue:

```c
ctx->qhWifiDisplay
```

---

## 3. Contracts

- `main/main.c` owns NVS, `esp_netif_init()`, and default event loop creation
  before scheduler startup.
- `components/wifi/` owns ESP-IDF WiFi setup, event handlers, state tracking,
  reconnect attempts, and IP capture.
- `main/app/wifi_app.c` owns FreeRTOS task polling and display status
  publishing.
- Credentials are resolved at boot by reading NVS keys `wifi_ssid` and
  `wifi_password` first; if a key is missing, the driver falls back to
  `WIFI_SSID` and `WIFI_PASSWORD` in `main/config.h`.
- WiFi credential changes sent through the CDC `CFG:wifi:*` commands are
  persisted by `cfg_app` and then trigger a short debounced `esp_restart()` so
  `wifi_init()` can consume the new NVS values on the next boot. The debounce
  window must allow back-to-back `CFG:wifi:ssid:*` and `CFG:wifi:pwd:*`
  commands from the PC App to both commit before reboot.
- Device layer must not send FreeRTOS queue messages. It exposes state through
  `wifi_get_state()`.
- App layer must not call ESP-IDF WiFi APIs directly for base connection state.
- Future MQTT/HTTP code waits for `wifi_get_state().status ==
  WIFI_DEVICE_ONLINE` or `got_ip == true` before starting cloud traffic.
- `components/ai_client/` depends on this contract: `ai_translate()` gates all
  HTTP calls on `wifi_get_state().status == WIFI_DEVICE_ONLINE`.
- AI HTTP calls must NOT retry when WiFi is offline — return error immediately.
- OLED portrait text is limited to 8 characters per line. WiFi status strings
  must stay within that width, for example:
  - `WiFi:--`
  - `WiFi:..`
  - `WiFi:Re`
  - `WiFi:OK`
  - `WiFi:FL`

---

## 4. Validation & Error Matrix

| Condition | Behavior |
|---|---|
| `WIFI_EVENT_STA_START` | Set `CONNECTING`, reset retry/IP state, call `esp_wifi_connect()` |
| `IP_EVENT_STA_GOT_IP` | Set `ONLINE`, set `got_ip`, store IPv4 address, reset retry count |
| `WIFI_EVENT_STA_DISCONNECTED` before retry limit | Set `RETRYING`, increment retry count, call `esp_wifi_connect()` |
| retry count reaches `WIFI_MAX_RETRY` | Set `FAILED`; do not crash or block other tasks |
| `esp_wifi_connect()` returns error in event handler | Set `FAILED` and log `esp_err_to_name(err)` |
| NVS WiFi credential key is absent at boot | Use the matching `main/config.h` fallback value |
| `CFG:wifi:ssid:*` or `CFG:wifi:pwd:*` saves successfully | Reply `CFG:ok`, schedule a short debounced soft reboot |
| Back-to-back `CFG:wifi:ssid:*` + `CFG:wifi:pwd:*` | Commit both NVS keys before the reboot fires |
| NVS WiFi credential write fails | Reply `CFG:err:*`; do not reboot |
| `ctx->qhWifiDisplay == NULL` | Drop status update; do not crash |
| display queue full | Drop status update; producer must not block |
| status text exceeds 8 characters | Shorten the text before merging |

---

## 5. Good / Base / Bad Cases

Good: future MQTT task waits for WiFi readiness through the state API:

```c
wifi_device_state_t state = wifi_get_state();
if (state.status == WIFI_DEVICE_ONLINE && state.got_ip) {
    /* Start or maintain MQTT publishing here. */
}
```

Base: WiFi app publishes short display status without knowing ESP-IDF internals:

```c
wifi_device_state_t state = wifi_get_state();
const char *text = wifi_get_status_text(state.status);
(void)xQueueSend(ctx->qhWifiDisplay, &msg, 0);
```

Bad: cloud or display code calls ESP-IDF WiFi APIs directly:

```c
// Don't do this in wifi_app.c or future MQTT code.
esp_wifi_connect();
```

Why: reconnection and state transitions belong to the WiFi device layer.

---

## 6. Tests Required

Required checks after WiFi changes:

- `git diff --check`
- `idf.py build`
- Verify WiFi status queue flow:
  - `task_wifi()` sends `display_msg_t` to `ctx->qhWifiDisplay`
  - `task_display()` consumes `ctx->qhWifiDisplay`
- Search for accidental direct ESP-IDF WiFi calls outside the device layer:

```bash
rg "esp_wifi_|esp_event_handler|esp_netif_create_default_wifi_sta" main/app components
```

Only `components/wifi/` should own base WiFi connection APIs.

Hardware check when a board/router is available:

- Set credentials through the PC App or serial CDC commands:
  `CFG:wifi:ssid:<ssid>` and `CFG:wifi:pwd:<password>`.
- Confirm the device replies `CFG:ok` for each command, reboots automatically
  after the debounce window, and then reads both NVS credentials on boot.
- If NVS credentials are absent, set `WIFI_SSID` / `WIFI_PASSWORD` in
  `main/config.h` and flash firmware.
- Confirm OLED transitions through connecting/retry/online states.
- Confirm wrong credentials lead to `WiFi:FL` and do not break keyboard/HID.

---

## 7. Wrong vs Correct

### Wrong

Starting MQTT or cloud upload without checking network readiness:

```c
/* Future cloud task */
mqtt_publish_pose_state();
```

### Correct

Gate cloud traffic on WiFi state:

```c
wifi_device_state_t state = wifi_get_state();
if (state.status == WIFI_DEVICE_ONLINE && state.got_ip) {
    mqtt_publish_pose_state();
}
```

### Wrong

Using display text too long for the portrait OLED line:

```c
return "WiFi:Online";
```

### Correct

Use a short status code that fits the 8-character line:

```c
return "WiFi:OK";
```
