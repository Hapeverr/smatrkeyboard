# IoT WiFi MVP research

## Question

What should "finish the WiFi module" mean for SmartKB if the project needs to
prepare for an IoT competition track but the team is still early in IoT
development?

## Summary

WiFi is the network access layer for IoT, not the whole IoT feature. A useful
MVP should first prove that the device can join a network, survive connection
failures, expose current network state to the app layer, and report status to
the display. MQTT or cloud upload should sit above this foundation.

## Common pattern

For ESP32/ESP-IDF projects, the usual layering is:

1. Initialize NVS, event loop, and netif.
2. Initialize WiFi in station mode.
3. Configure SSID/password.
4. Start WiFi and connect.
5. React to WiFi and IP events.
6. Publish a device-local state such as disconnected, connecting, connected,
   got IP, or failed.
7. Let higher layers start MQTT/HTTP only after IP is available.

## Mapping to this repo

SmartKB already has:

* NVS, `esp_netif`, and event loop initialized in `main/main.c`.
* `components/wifi/` as the device layer.
* `main/app/wifi_app.c` as the FreeRTOS task layer.
* `ctx->qhWifiDisplay` for WiFi-to-display status text.
* `WIFI_SSID` and `WIFI_PASSWORD` in `main/config.h`.

That means the WiFi driver task can be finished without changing the scheduler
shape. The most useful immediate boundary is:

* `components/wifi/`: owns ESP-IDF WiFi setup, event handlers, state tracking,
  connect/reconnect.
* `main/app/wifi_app.c`: polls or waits for state changes and sends display
  messages. Later it can start MQTT publish logic after the state is connected.

## Recommended MVP

Implement WiFi station connect/retry/status first. Keep MQTT as a documented
next step unless the user explicitly needs a cloud demo in this same task.

Reasons:

* It reduces risk near the end of the driver bring-up phase.
* It keeps keyboard/HID functionality independent of network availability.
* It gives a clear teaching path: network access first, protocol second,
  cloud/product logic third.
* It avoids forcing broker credentials, TLS certificates, and topic design into
  the base driver task.

## Future IoT path

After WiFi is stable:

1. Add an MQTT component or extend the WiFi app with an MQTT client.
2. Define telemetry messages: pose warning, typing activity, WPM, device online.
3. Define command topics: buzzer test, display message, posture threshold.
4. Add authentication/TLS if the demo broker or cloud platform requires it.
5. Consider runtime provisioning only after the demo data path works.
