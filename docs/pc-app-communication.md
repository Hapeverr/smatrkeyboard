# SmartKB PC App Communication

## Two-Port Debug Workflow

On the custom ESP32-S3 hardware, keep normal device communication separate from
firmware logs:

- Type-C native USB is the functional device port. The schematic connects
  Type-C `DP` to ESP32-S3 `IO20` and `DN` to `IO19`, so this port carries USB
  HID and the SmartKB CDC protocol for the PC App.
- USB-TTL is the debug monitor port. Use it only for UART logs and
  `idf.py monitor`.

USB-TTL wiring:

```text
USB-TTL RX  -> ESP32-S3 TXD0
USB-TTL TX  -> ESP32-S3 RXD0
USB-TTL GND -> ESP32-S3 GND
```

This prevents the PC App from competing with `idf.py monitor` for the same
Windows COM port.

## CDC Port Detection

The PC App detects SmartKB by opening candidate serial ports and using a
protocol handshake:

```text
PC App -> ESP32: PING
ESP32  -> PC App: PONG:SmartKB
```

A port that is busy, unavailable, or does not return `PONG:SmartKB` is skipped.

## Manual Port Override

Auto-detection is the normal path. For debugging, add an optional override to:

```text
%APPDATA%\SmartKB\smartkb_config.json
```

Example:

```json
{
  "serial_port_override": "COM21"
}
```

The override is tried first, but it must still pass the `PING` handshake before
the PC App marks SmartKB as connected.
