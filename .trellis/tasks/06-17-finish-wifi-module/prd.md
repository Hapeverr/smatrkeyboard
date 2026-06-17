# brainstorm: finish wifi module

## Goal

Finish the SmartKB WiFi module as the last core driver path and prepare the
project for later IoT work. The immediate MVP should make the ESP32-S3 connect
to a configured WiFi access point, maintain/report connection state, and keep a
clean extension point for MQTT or cloud data upload without blocking the
keyboard/HID/display/pose/buzzer paths.

## What I already know

* User wants to finish the WiFi module next.
* User is concerned about IoT because the competition track requires it, but
  has not worked with IoT development before.
* WiFi is important for IoT, but it is the network access layer. The IoT value
  comes from what the device exchanges after networking: telemetry upload,
  command receive, cloud/app/dashboard integration, or remote configuration.
* Existing project is ESP32-S3 firmware using ESP-IDF, FreeRTOS, and a
  device/app split.
* Existing `main/main.c` already initializes NVS, `esp_netif`, and the default
  event loop before starting scheduler tasks.
* Existing WiFi files:
  * `components/wifi/wifi_device.c`
  * `components/wifi/include/wifi_device.h`
  * `main/app/wifi_app.c`
  * `main/app/wifi_app.h`
  * `components/wifi/CMakeLists.txt`
* Current `wifi_init()` creates a default STA netif, initializes `esp_wifi`,
  and sets STA mode, but it does not configure SSID/password, register event
  handlers, start WiFi, connect, or expose status.
* Current `task_wifi()` only logs that the task is running and loops every
  200 ms with a TODO: connect to AP, maintain connection, MQTT publish, and
  use `ctx->qhWifiDisplay`.
* `main/config.h` currently has placeholder `WIFI_SSID` and `WIFI_PASSWORD`
  macros.
* Scheduler already has `ctx->qhWifiDisplay`, `SchedQueueWifiDisplay`, and a
  queue from WiFi to display using `display_msg_t`.

## Assumptions (temporary)

* For this project stage, the WiFi MVP should prioritize reliable station-mode
  connection and visible status over full cloud/MQTT integration.
* Credentials can remain compile-time macros in `main/config.h` for now,
  because the project already centralizes configuration there and forbids
  private per-component Kconfig.
* MQTT should be designed as the next layer after WiFi is stable, not mixed
  into a first-pass driver unless the user explicitly wants a demo upload now.
* The device should not block other tasks while WiFi is connecting or retrying.

## Open Questions

* None.

## Requirements (evolving)

* Keep ESP-IDF WiFi/netif/event operations inside `components/wifi/`.
* Keep FreeRTOS task loop, display status publishing, and future cloud policy
  in `main/app/wifi_app.c`.
* Use `WIFI_SSID` and `WIFI_PASSWORD` from `main/config.h`; do not hardcode
  credentials elsewhere.
* WiFi should run in STA mode.
* WiFi task should be non-disruptive to keyboard/HID/display/pose/buzzer tasks.
* WiFi task should publish human-readable status to `ctx->qhWifiDisplay` when
  state changes or periodically.
* WiFi status messages shown on OLED should use short English text within the
  8-character portrait OLED line width, such as `WiFi:..`, `WiFi:OK`,
  `WiFi:Re`, and `WiFi:FL`.
* Preserve a clear extension point for future MQTT/IoT telemetry.
* MVP scope is WiFi foundation only: STA connection, retry/status tracking,
  queryable state, and OLED status reporting. MQTT/cloud upload is deferred.
* Project reality: calendar time is about 20 days, but effective development
  time is expected to be closer to 10 days. Favor demo reliability over
  ambitious cloud/AI complexity.
* The user does not need to manage low-level WiFi implementation details during
  normal use. Usage should be limited to setting SSID/password in `config.h`,
  building/flashing, and reading OLED/log status.

## Acceptance Criteria (evolving)

* [x] `wifi_init()` configures and starts ESP-IDF WiFi STA using project config.
* [x] WiFi connection, disconnection, and IP acquisition are handled through
      ESP-IDF event callbacks or an equivalent non-blocking mechanism.
* [x] WiFi state can be queried from app code without directly using ESP-IDF
      WiFi internals.
* [x] `task_wifi()` sends status messages through `ctx->qhWifiDisplay`.
* [x] OLED WiFi status text is short English text suitable for the existing
      display path.
* [x] Failed connection or wrong credentials does not crash the firmware.
* [x] Existing keyboard/HID/display/pose/buzzer behavior remains decoupled.
* [x] MQTT/cloud logic is not required for this task, but the WiFi state API is
      clean enough for a later MQTT task to wait for "connected/got IP".
* [x] `git diff --check` passes.
* [x] `idf.py build` passes.

## Definition of Done

* Implementation follows device/app layering.
* Build passes with no new warnings.
* PRD and task context are updated with the confirmed design.
* Spec update is considered if WiFi work reveals reusable IoT/WiFi contracts.
* Hardware-test notes are recorded if behavior is uncertain without the board.

## Out of Scope (explicit)

* Captive portal or runtime WiFi provisioning.
* Mobile app or cloud dashboard.
* TLS certificate management.
* Persistent credential editing UI.
* Requiring the user to understand ESP-IDF WiFi internals before using the
  module.
* Full IoT product protocol design.
* Reworking display rendering beyond receiving WiFi status text.
* Blocking keyboard/HID operation on network availability.

## Research References

* [`research/iot-wifi-mvp.md`](research/iot-wifi-mvp.md) - WiFi is the IoT
  access layer; MVP should separate network readiness from later cloud logic.

## Research Notes

### Feasible approaches here

**Approach A: WiFi foundation only** (Recommended)

* How it works: implement STA connect/retry/status query and display status.
* Pros: lowest risk, gives the board a real IoT entry point, and keeps later
  MQTT/cloud work clean.
* Cons: does not yet demonstrate cloud upload.
* Decision: selected for this task.

**Approach B: WiFi plus MQTT-ready interface**

* How it works: implement WiFi foundation and add config/type stubs or helper
  boundaries for future MQTT telemetry, but do not start an MQTT client yet.
* Pros: still low risk and teaches the future architecture.
* Cons: slightly more code that is not fully used in this task.

**Approach C: WiFi plus demo MQTT publish**

* How it works: connect WiFi, add MQTT client, and publish a simple status or
  pose/keyboard metric to a broker.
* Pros: stronger IoT demo.
* Cons: higher risk now: broker URL, credentials, TLS/plain MQTT choice, topic
  naming, reconnect policy, and test environment all become part of this task.

## Technical Notes

* Files inspected:
  * `main/main.c`
  * `main/config.h`
  * `main/task_table.c`
  * `main/CMakeLists.txt`
  * `components/wifi/wifi_device.c`
  * `components/wifi/include/wifi_device.h`
  * `components/wifi/CMakeLists.txt`
  * `main/app/wifi_app.c`
  * `main/app/wifi_app.h`
  * `.trellis/spec/backend/directory-structure.md`
  * `.trellis/spec/backend/quality-guidelines.md`
  * `.trellis/spec/firmware/index.md`
* Relevant repo constraints:
  * Device/app split is required.
  * App `.c` files include only their own app header by default.
  * App-to-app communication goes through FreeRTOS queues in `stSchedCtxTdf`.
  * Project config belongs in `main/config.h`, not private component Kconfig.
  * New or changed behavior must pass `idf.py build`.
* Verification:
  * `git diff --check` passed.
  * `idf.py build` passed using the known Codex ESP-IDF environment invocation
    with `IDF_TOOLS_PATH=C:\Espressif`,
    `IDF_PYTHON_ENV_PATH=C:\Espressif\tools\python\v5.5.4\venv`,
    and `IDF_CCACHE_ENABLE=0`; generated `build/smartkb.bin`.

## Decision (ADR-lite)

**Context**: The project is entering the final driver stage, and the AIoT track
requires networking plus an AI angle. The team has limited practical time left,
so the WiFi task should reduce risk and create a foundation for later IoT work.

**Decision**: Implement the WiFi foundation only in this task: STA connection,
event-driven state tracking, reconnect behavior, status query, and OLED status
publishing.

**Consequences**: This does not yet prove cloud upload, but it gives future MQTT
or HTTP work a stable "network is ready" boundary. It also keeps the current
keyboard/HID/display/pose/buzzer paths independent from network failures.
