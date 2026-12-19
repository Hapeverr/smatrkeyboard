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

## 固件编译与烧录

在已激活的 ESP-IDF 终端中运行以下命令。使用 **ESP-IDF v5.5.4** 可复用仓库里的依赖锁文件。

```bash
git clone https://github.com/Hapeverr/smatrkeyboard.git
cd smatrkeyboard
idf.py build
```

工程默认选择 **ESP32-S3** 和 **1500 KiB 应用分区**。首次构建需要联网下载 `dependencies.lock` 锁定的组件。如果旧检出已生成了不同的芯片目标或分区配置，请保留所需的自定义设置，再用新检出重新编译。

连接开发板后烧录。把 `COM3` 换成开发板对应的烧录串口，Linux 上通常是 `/dev/ttyUSB0` 或 `/dev/ttyACM0`。

```bash
idf.py -p COM3 flash monitor
```

按 `Ctrl+]` 退出监视器。Windows 上位机通过开发板的原生 USB 口使用 USB CDC 和 HID。开发板同时带 USB 转串口时，两个接口可能对应不同的 COM 端口。

## Windows 上位机

在安装好 Python 3.12 的 Windows 终端中执行以下命令。

```powershell
cd pc_app
py -3.12 -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt
.\.venv\Scripts\python.exe main.py
```

也可以双击 `pc_app/SmartKB.bat` 启动。托盘图标的「打开设置」会打开 [本地控制面板](http://127.0.0.1:8520)。执行 `pc_app\build.bat` 可以生成 `pc_app\dist\SmartKB.exe`。

在控制面板里配置自己的 Wi‑Fi 和 AI 服务。AI 接口需要使用 HTTPS 的完整地址并直接返回结果。触发剪贴板翻译或 AI 操作时，键盘会把提交的文本发送给配置的服务。桌面配置和应用日志位于 `%APPDATA%\SmartKB`。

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
└── managed_components/         # ESP-IDF 托管依赖（构建时按锁文件下载）
```

**分层原则：**
- `components/` = device 层 → 只管硬件初始化，**禁止**调 `xTaskCreate` / `vTaskDelay` / `xQueueSend`
- `main/app/` = app 层 → FreeRTOS 任务函数，通过 `stSchedCtxTdf` 里的队列收发数据
