# MPU6050 I2C Address Notes

## Sources

* User-provided local PDF:
  `C:\Users\lenovo\Desktop\C24112_姿态传感器-陀螺仪_MPU-6050_规格书_姿态传感器_陀螺仪_MPU-6050_英文规格书.PDF`
* Existing repo files:
  * `main/config.h`
  * `components/pose/pose_device.c`
  * `components/i2c/i2c_bus.c`
  * `.trellis/spec/firmware/i2c-display-conventions.md`

## Datasheet Findings

The PDF text extraction shows:

* Electrical characteristics table lists I2C address bits:
  * `AD0 = 0` -> `1101000`
  * `AD0 = 1` -> `1101001`
* Digital interface section says the slave address is `b110100X`, 7 bits long.
* The LSB of the 7-bit address is determined by the logic level on AD0.
* Pin table identifies AD0 as the I2C slave address LSB.

These binary 7-bit addresses map to:

* AD0 low: `0b1101000` = `0x68`
* AD0 high: `0b1101001` = `0x69`

## Repo Findings

* `main/config.h` says device addresses are 7-bit addresses.
* At task start, the dirty working tree had an experiment where
  `MPU6050_I2C_ADDR` was `0xD0` and `MPU6050_I2C_ALT_ADDR` was `0x68`.
* User clarified the original `0x68 / 0x69` configuration had already failed;
  the `0xD0` value was only a later test, not the original root cause.
* `pose_device.c` uses `I2C_ADDR_BIT_LEN_7` when attaching the selected device.
* `pose_device.c` probes `MPU6050_I2C_ADDR` first, then
  `MPU6050_I2C_ALT_ADDR`.
* `components/i2c/i2c_bus.c` comments already describe the MPU6050 address as
  `0x68`.

## Conclusion

`0xD0` is not a valid 7-bit address for the ESP-IDF v5 API usage in this repo.
It is the 8-bit write-address representation of `0x68 << 1`. The code should
probe 7-bit `0x68` and optionally `0x69` for AD0-high boards.

## Runtime Diagnostic Result

User flashed diagnostic firmware and reported:

```text
I2C scan found 0x3C
I2C scan done, found 1 device(s)
I2C probe 0x68: ESP_ERR_NOT_FOUND
I2C probe 0x69: ESP_ERR_NOT_FOUND
MPU6050 not found at 0x68 or 0x69
```

This confirms the shared I2C bus is alive enough to see the OLED at `0x3C`.
Since the MPU6050 does not ACK at either valid 7-bit address, the remaining
likely causes are hardware-side: MPU6050 power/GND, SDA/SCL continuity, AD0
state, soldering, module pinout mismatch, or failed/unmounted sensor.
