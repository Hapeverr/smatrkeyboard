# TinyUSB HID 键盘驱动约定

> 基于 `smartkb-hid-driver` 任务的实战经验。写/改 USB HID 代码前必读。

---

## 1. Scope / Trigger

- **Trigger**：在 `components/hid/` 下写代码、新增 USB 设备类、修改 USB 描述符
- **适用**：ESP32-S3 + ESP-IDF v5.5.x + TinyUSB 托管组件

---

## 2. Signatures

### Device 层公开 API（`components/hid/include/hid_device.h`）

```c
void hid_init(void);
void hid_keyboard_report(uint8_t modifier, const uint8_t keycode[6]);
```

### TinyUSB 回调签名（必须严格匹配，否则链接报错）

```c
// 设备描述符
uint8_t const *tud_descriptor_device_cb(void);

// 配置描述符块（配置 + 接口 + HID类 + 端点）
uint8_t const *tud_descriptor_configuration_cb(uint8_t index);

// HID 报告描述符
uint8_t const *tud_hid_descriptor_report_cb(uint8_t instance);

// 字符串描述符（UTF-16LE）
uint16_t const *tud_descriptor_string_cb(uint8_t index, uint16_t langid);

// HID 报告完成回调
void tud_hid_report_complete_cb(uint8_t itf, uint8_t const *report, uint16_t len);

// GET_REPORT 回调（引导键盘不实现，返回 0 = STALL）
uint16_t tud_hid_get_report_cb(uint8_t itf, uint8_t report_id,
                               hid_report_type_t report_type,
                               uint8_t *buffer, uint16_t reqlen);

// SET_REPORT 回调（LED 状态入口，暂不处理）
void tud_hid_set_report_cb(uint8_t itf, uint8_t report_id,
                           hid_report_type_t report_type,
                           uint8_t const *buffer, uint16_t bufsize);
```

### 键盘报告格式（8 字节 Boot Protocol）

```
字节 0: 修饰键位图（8 bit 各对应一个修饰键）
字节 1: 保留（永远 0x00）
字节 2~7: 6 个键码槽（HID Usage ID，0=松开）
```

---

## 3. Contracts

### 工程依赖

| 文件 | 作用 | 必须？ |
|------|------|--------|
| `main/idf_component.yml` | 声明 `espressif/tinyusb (>=0.17.0)` | ✅ |
| `tusb_config.h` | TinyUSB 全局配置（至少 `CFG_TUD_HID`） | ✅ |
| `usb_descriptors.h` | 4 个描述符回调声明 | ✅ |
| `usb_descriptors.c` | 5 层 USB 描述符 + 4 个回调实现 | ✅ |
| `include/hid_device.h` | device 层公开 API | ✅ |
| `hid_device.c` | TinyUSB 初始化 + 报告发送 + 3 个回调 | ✅ |

### 编译接线

- 根 `CMakeLists.txt`：`include_directories(components/hid)` — 让 TinyUSB 找到 `tusb_config.h`
- `components/hid/CMakeLists.txt`：依赖 `espressif__tinyusb` + `log`
- menuconfig：用户手动开 `CONFIG_TINYUSB_ENABLED=y`（不自动改 sdkconfig）

### 分层约束

```
device 层 (components/hid/)  → 纯硬件/USB 操作，不调 FreeRTOS API
app 层 (main/app/)           → FreeRTOS task，调 device 层 API，管队列
```

---

## 4. Validation & Error Matrix

| 条件 | 行为 | 原因 |
|------|------|------|
| `tusb_init()` 返回 false | LOG 错误，return | TinyUSB 未在 menuconfig 开启 |
| `tud_hid_ready()` 返回 false | 静默丢弃本次报告 | 上个报告还在发送中，app 层下次扫描会重试 |
| 传给 `tud_descriptor_string_cb()` 无效 index | 返回 NULL | 主机收到 STALL |
| `desc_hid_report` 声明在 `desc_configuration` 之后 | 编译失败 | `sizeof(desc_hid_report)` 需要前置声明 |

---

## 5. Good / Base / Bad Cases

### Good — 标准引导键盘（本项目采用）

```c
// 接口描述符：bInterfaceClass=0x03, bInterfaceSubClass=0x01, bInterfaceProtocol=0x01
// 报告描述符：TUD_HID_REPORT_DESC_KEYBOARD()
// 结果：BIOS 和操作系统都能识别，免驱
```

### Base — 最小可用

```c
// 同上，但 LED 回调空实现、GET_REPORT 返回 0
// 结果：键盘能用，但 CapsLock 灯不亮
```

### Bad — 非引导模式

```c
// bInterfaceSubClass=0x00（No Subclass）
// 结果：操作系统加载完整 HID 驱动后能用，但 BIOS 阶段键盘废了
```

### Bad — 描述符声明顺序错误

```c
// desc_configuration 用到 sizeof(desc_hid_report)
// 但 desc_hid_report 定义在后面 → 编译失败
```

---

## 6. Tests Required

| 测试 | 类型 | 断言点 |
|------|------|--------|
| `idf.py build` 零错误 | 编译 | 所有 .c 编译通过，链接成功 |
| 描述符回调返回非 NULL | 运行时 | `tud_descriptor_device_cb()` 等返回有效指针 |
| `hid_keyboard_report()` 在 `!tud_hid_ready()` 时不崩溃 | 运行时 | 传入任意 modifier/keycode，函数安全返回 |
| 文件行数 | 静态 | 每个 .c/.h 文件 ≤ 400 行 |
| `tusb_config.h` 被找到 | 编译 | `#include "tusb_config.h"` 不报 file not found |

---

## 7. Wrong vs Correct

### Wrong — device 层调 FreeRTOS

```c
// ❌ device 层不应该知道 FreeRTOS 的存在
void hid_init(void) {
    tusb_init();
    xTaskCreate(...);  // 别在 device 层创建任务！
}
```

### Correct — device 层只做硬件操作

```c
// ✅ TinyUSB 内部有自己的任务，device 层不用管
void hid_init(void) {
    if (!tusb_init()) {
        ESP_LOGE(TAG, "tusb_init() failed");
        return;
    }
}
```

### Wrong — 写死报告描述符长度

```c
// ❌ 换宏或换报告格式时容易忘改
112:   64, 0x00,   // 写死的长度
```

### Correct — 用 sizeof 自动算

```c
// ✅ 换 TUD_HID_REPORT_DESC_* 宏自动适配
112:    (uint8_t)(sizeof(desc_hid_report)),
113:    (uint8_t)(sizeof(desc_hid_report) >> 8),
```

---

## 接口描述符速查

```
bInterfaceClass    = 0x03  ← HID（主机据此加载 hidclass.sys / usbhid）
bInterfaceSubClass = 0x01  ← Boot Interface（BIOS 阶段就能用）
bInterfaceProtocol = 0x01  ← Keyboard（不是 Mouse = 0x02）
```

三元组 `0x03 / 0x01 / 0x01` = "我是 HID 引导协议键盘"。

---

## 回调机制速查

TinyUSB 内部有 **weak（弱符号）** 空回调，咱写**同名强符号**函数覆盖它：

```c
// TinyUSB 内部（弱符号，咱看不见源码也能猜到）：
__attribute__((weak))
void tud_hid_set_report_cb(...) { /* 什么都不做 */ }

// 咱的代码（强符号，链接时覆盖上面的）：
void tud_hid_set_report_cb(...) { /* 处理 LED */ }
```

类比：STM32 的 `USART1_IRQHandler()`。函数名对了 = 回调入口对了。

---

## USB 复合设备（HID + CDC）

> Trigger: 为现有 HID 键盘新增 CDC 串口设备类。

### tusb_config.h

```c
#define CFG_TUD_CDC               1
#define CFG_TUD_CDC_RX_BUFSIZE    64
#define CFG_TUD_CDC_TX_BUFSIZE    64
```

### 配置描述符布局（HID + CDC）

单接口 34 字节 → 复合 100+ 字节。必须加 **IAD 描述符** 关联 CDC 两个子接口。

```
[配置 9B] → wTotalLength=100+, bNumInterfaces=3
[IAD 8B]  → 绑 CDC Comm #0 + CDC Data #1
[Comm接口 9B + 功能描述符 19B + 通知端点 7B]
[Data接口 9B + OUT端点 7B + IN端点 7B]
[HID接口 9B + 类描述符 9B + IN端点 7B]
```

### 端点编号规则（关键）

CDC 吃掉 #1 #2 #3，HID 用 #4：
```
EP 0x81 → CDC 通知 IN  (中断)
EP 0x02 → CDC 数据 OUT (批量)
EP 0x83 → CDC 数据 IN  (批量)
EP 0x84 → HID 键盘 IN  (中断)
```

**编号不冲突，HID bInterfaceNumber 从 0→2。**

### IAD 描述符

用 `TUSB_DESC_INTERFACE_ASSOCIATION`（不用裸 `0x0B`）。

---

## 设计决策

| # | 决策 | 选择 | 理由 |
|---|------|------|------|
| 1 | USB VID/PID | VID=0x303A (Espressif), PID=0x4002 | 开发/原型阶段用测试值 |
| 2 | 键盘报告格式 | Boot Protocol, 6KRO | BIOS 兼容，免驱，简单 |
| 3 | 修饰键策略 | API 直接传参 | device 层不猜键码含义 |
| 4 | LED 指示灯 | 暂不实现 | 硬件未到，描述符已预留通道 |
| 5 | Report ID | 不用（=0） | 只有一个 HID 接口，非复合 HID |
| 6 | USB 复合设备 | HID + CDC 双设备 | 一根 USB 线同时键盘+串口通信 |
| 7 | CDC 端点 | EP#1#2#3 CDC, EP#4 HID | 端点编号不可冲突 |
---

## ESP-IDF 5.5.4 + TinyUSB 0.19.x Build Contract

### Scope / Trigger

Use this contract when editing `components/hid/tusb_config.h` or
`components/hid/CMakeLists.txt` for the SmartKB USB HID keyboard.

### Required `tusb_config.h` macros

`CFG_TUD_HID` is not enough by itself. The device stack and ESP32-S3 root port
mode must be explicit:

```c
#define CFG_TUD_ENABLED           1
#define CFG_TUD_MAX_SPEED         OPT_MODE_DEFAULT_SPEED
#define CFG_TUSB_RHPORT0_MODE     (OPT_MODE_DEVICE | OPT_MODE_FULL_SPEED)
#define CFG_TUD_HID               1
```

### Required CMake link option

When TinyUSB is linked as the managed `espressif__tinyusb` static component,
force the project HID report descriptor callback to be retained:

```cmake
target_link_options(${COMPONENT_LIB} INTERFACE "-Wl,-u,tud_hid_descriptor_report_cb")
```

### Validation / Error Matrix

| Condition | Expected behavior |
| --- | --- |
| Missing `CFG_TUD_ENABLED` / `CFG_TUSB_RHPORT0_MODE` | Device stack or rhport setup may not be enabled as intended |
| Missing forced callback retention | Link can fail or TinyUSB can resolve the weak descriptor path instead of the project callback |
| Contract present | `idf.py build` links and generates `build/smartkb.bin` |

### Wrong vs Correct

Wrong:

```c
#define CFG_TUD_HID 1
```

Correct:

```c
#define CFG_TUD_ENABLED           1
#define CFG_TUD_MAX_SPEED         OPT_MODE_DEFAULT_SPEED
#define CFG_TUSB_RHPORT0_MODE     (OPT_MODE_DEVICE | OPT_MODE_FULL_SPEED)
#define CFG_TUD_HID               1
```
