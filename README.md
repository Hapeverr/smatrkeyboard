# SmartKB — 智键AIoT智能键盘

基于 ESP32-S3 的智能键盘固件，支持 USB HID 键鼠输出、姿态感应、OLED 显示、WiFi 联网、RGB 灯效。

---

## 🧰 硬件清单

| 模块 | 型号/说明 | 数量 |
|------|-----------|------|
| 主控 | ESP32-S3 开发板 | 1 |
| 键盘矩阵 | 6×17 机械键盘矩阵 | 1 |
| OLED 显示屏 | SSD1309 (I2C, 128×64) | 1 |
| 姿态传感器 | MPU6050 (I2C) | 1 |
| RGB LED | WS2812B | 1 |
| 蜂鸣器 | 有源蜂鸣器 | 1 |

### 引脚接线表

| 外设 | GPIO | 说明 |
|------|------|------|
| 键盘行线 R0~R5 | 1, 2, 3, 4, 5, 6 | 输出 |
| 键盘列线 C0~C16 | 11~18, 21, 35~42 | 输入上拉 |
| I2C0 SDA | 8 | SSD1309 + MPU6050 共享 |
| I2C0 SCL | 9 | 同上 |
| 蜂鸣器 | 10 | LEDC PWM |
| RGB LED | 47 | WS2812B 单线 |

---

## 💻 环境搭建（第一次必读）

### 1. 安装 ESP-IDF

- 版本要求：**v5.5.x**（Windows / Linux / macOS 均可）
- 推荐用 VS Code + ESP-IDF 插件，或者命令行直接搞

### 2. 克隆仓库

```bash
git clone https://github.com/Hapeverr/smatrkeyboard.git
cd smatrkeyboard
```

### 3. 编译

```bash
idf.py build
```

第一次编译会下载依赖组件（tinyusb、led_strip、ssd1309），等几分钟就好。之后增量编译很快。

### 4. 烧录

```bash
idf.py -p COM3 flash monitor
```

把 `COM3` 换成你电脑上 ESP32-S3 的串口号。`monitor` 会同时打开串口日志，`Ctrl+]` 退出。

---

## 📁 项目结构

```
smatrkeyboard/
├── main/                       # 固件入口 + 应用任务层
│   ├── config.h                # 全部硬件引脚 & 参数定义（唯一真相源）
│   ├── idf_component.yml       # 依赖声明 (tinyusb, led_strip, ssd1309)
│   ├── CMakeLists.txt
│   └── app/                    # 各模块的 FreeRTOS 任务实现
│       ├── keyboard_app.c/h    # 键盘扫描 → 事件分发
│       ├── hid_app.c/h         # USB HID 报告发送
│       ├── display_app.c/h     # OLED 显示更新
│       ├── pose_app.c/h        # MPU6050 姿态读取 + 倾斜检测
│       ├── buzzer_app.c/h      # 蜂鸣器告警命令消费
│       ├── wifi_app.c/h        # WiFi STA 连接管理
│       ├── rgb_app.c/h         # WS2812B 灯效控制
│       └── stats_app.c/h       # WPM 击键统计 (NVS 持久化)
├── components/                 # 设备驱动层（纯硬件，不调 FreeRTOS API）
│   ├── keyboard/               # 键盘矩阵扫描驱动
│   ├── hid/                    # TinyUSB HID 键盘描述符 + 初始化
│   ├── display/                # SSD1309 OLED 驱动
│   ├── i2c/                    # I2C0 共享总线管理
│   ├── pose/                   # MPU6050 姿态驱动
│   ├── buzzer/                 # LEDC 蜂鸣器驱动
│   ├── wifi/                   # WiFi STA 驱动
│   ├── rgb/                    # WS2812B RMT 驱动
│   ├── stats/                  # WPM 统计 + NVS 读写
│   └── scheduler/              # FreeRTOS task/queue 统一管理
└── managed_components/         # ESP-IDF 托管依赖（已提交，不需要额外下载）
```

**分层原则：**
- `components/` = device 层 → 只管硬件初始化，**禁止**调 `xTaskCreate` / `vTaskDelay` / `xQueueSend`
- `main/app/` = app 层 → FreeRTOS 任务函数，通过 `stSchedCtxTdf` 里的队列收发数据

---


