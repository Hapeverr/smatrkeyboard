# Research: SmartKB FreeRTOS Task Communication Patterns

- **Query**: 全面理解 SmartKB 项目中所有 FreeRTOS 任务间的通信方式
- **Scope**: internal
- **Date**: 2026-06-18

---

## 1. 总体架构概览

### 1.1 分层架构

```
┌──────────────────────────────────────────────────────────────────┐
│                        app_main() (main.c)                       │
│              vSchedInit(taskTable, queueTable) → vSchedStart()    │
└────────────────────────────┬─────────────────────────────────────┘
                             │ 传入 stSchedCtxTdf *ctx
   ┌─────────────────────────┼─────────────────────────────────┐
   │                   App Layer (main/app/*.c)                  │
   │                                                             │
   │  ┌──────────┐  ┌──────┐  ┌────────┐  ┌───────┐            │
   │  │ keyboard │  │ hid  │  │ display│  │ pose  │            │
   │  │  (prio5) │  │(prio6)│  │ (prio3)│  │(prio4)│            │
   │  └──┬─┬─┬───┘  └──┬───┘  └─┬──┬─┬─┘  └───┬───┘            │
   │     │ │ │         │        │  │  │        │                │
   │     │ │ │    ┌────┘        │  │  │        │                │
   │  ┌──┘ │ └────┤============┤  │  │   ┌────┘                │
   │  │    │      │            │  │  │   │                     │
   │  │  ┌─┼──────┼────────────┼──┘  │   │                     │
   │  │  │ │      │            │     │   │                     │
   │  └──┼─┼──────┼────────────┼─────┼───┼─────────────────┐  │
   │     │ │      │            │     │   │                 │  │
   │  ┌──┘ │  ┌───┼────────────┼──┐  │   │   ┌──────┐ ┌──┴──┐│
   │  │stats│  │buzzer│  ┌─────┼──┼──┼───┼───┤ wifi │ │ rgb  ││
   │  │(3)  │  │ (2)  │  │     │  │  │   │   │ (1)  │ │ (2)  ││
   │  └─────┘  └──────┘  │  ═══════ Queue (FreeRTOS)  ═══    ││
   │                      │  ───── 直接函数调用（同步）        ││
   └──────────────────────┼───────────────────────────────────┘
                          │
   ┌──────────────────────┼───────────────────────────────────┐
   │               Device Layer (components/*/include/)        │
   │                                                           │
   │  keyboard  │  hid   │ display │  pose  │ buzzer │ wifi │  │
   │  _device.c │_device │_device  │_device │_device │_device│  │
   │            │  .c    │  .c     │  .c    │  .c    │  .c   │  │
   │                    stats_device.c         rgb_device.c   │
   └───────────────────────────────────────────────────────────┘
```

### 1.2 启动流程

`main.c:app_main()` (line 20-37) 启动顺序:

1. NVS flash 初始化
2. TCP/IP 协议栈初始化
3. `vSchedInit(taskTable, TASK_COUNT, queueTable, QUEUE_COUNT)` — 创建 7 个队列 + 调用 8 个 init 函数
4. `vSchedStart()` — 创建 8 个 FreeRTOS task
5. FreeRTOS 内核接管调度

---

## 2. 调度框架核心

### 2.1 数据结构

**任务配置** (`scheduler.h:35-42`, `stSchedTaskCfgTdf`):
```c
typedef struct {
    const char *pcName;         // 任务名称
    void (*pfnTask)(void *);    // 任务函数入口
    void (*pfnInit)(void);      // 硬件初始化函数
    uint32_t ulPeriodMs;        // 期望执行周期（ms）
    uint32_t ulStackSize;       // 栈大小（字节）
    UBaseType_t ucPriority;     // FreeRTOS 优先级（越大越高）
} stSchedTaskCfgTdf;
```

**队列配置** (`scheduler.h:49-54`, `stSchedQueueCfgTdf`):
```c
typedef struct {
    uint32_t ulItemSize;    // 每个元素大小（字节）
    uint32_t ulMaxItems;    // 队列最大容量
    int      iTaskA;        // 生产者 task 在 taskTable[] 中的索引
    int      iTaskB;        // 消费者 task 在 taskTable[] 中的索引
} stSchedQueueCfgTdf;
```

**上下文"篮子"** (`config.h:148-156`, `stSchedCtxTdf`):
```c
typedef struct {
    QueueHandle_t qhKeyboardStats;      // 键盘→WPM统计
    QueueHandle_t qhKeyboardHid;        // 键盘→USB HID报告
    QueueHandle_t qhKeyboardDisplay;    // 键盘→OLED显示
    QueueHandle_t qhPoseDisplay;        // 姿态传感器→OLED
    QueueHandle_t qhWifiDisplay;        // WiFi状态→OLED
    QueueHandle_t qhBuzzerCommand;      // App→蜂鸣器
    QueueHandle_t qhRgbCommand;         // App→RGB
} stSchedCtxTdf;
```

**队列 ID 枚举** (`config.h:164-173`, `emSchedQueueIdTdf`):
```c
typedef enum {
    SchedQueueKbdStats = 0,
    SchedQueueKbdHid,
    SchedQueueKbdDisplay,
    SchedQueuePoseDisplay,
    SchedQueueWifiDisplay,
    SchedQueueBuzzerCommand,
    SchedQueueRgbCommand,
    SchedQueueMax
} emSchedQueueIdTdf;
```

### 2.2 初始化流程 (`scheduler.c:28-92`)

`vSchedInit()` 分两阶段:

**Phase 1 — 创建队列** (scheduler.c:48-77): 用 `queueSlots[]` 数组将 `emSchedQueueIdTdf` 枚举值映射到 `s_stCtx` 的字段地址，逐个 `xQueueCreate()`。

**Phase 2 — 调用硬件 init** (scheduler.c:82-91): 按 taskTable 顺序调用每个 `pfnInit` 函数。

### 2.3 启动流程 (`scheduler.c:99-122`)

`vSchedStart()`: 遍历 taskTable，逐个 `xTaskCreate()`，传入 `&s_stCtx` 作为参数。所有 task 共享同一个上下文指针。

---

## 3. 8 个任务配置表 (`task_table.c`)

| 索引 | 任务名   | 入口函数     | Init 函数      | 周期  | 栈     | 优先级 |
|------|---------|-------------|---------------|-------|--------|-------|
| 0    | keyboard | task_keyboard | keyboard_init | 50ms  | 4096   | 5     |
| 1    | display  | task_display | display_init  | 100ms | 4096   | 3     |
| 2    | pose     | task_pose    | pose_init     | 50ms  | 4096   | 4     |
| 3    | hid      | task_hid     | hid_init      | 10ms  | 4096   | 6     |
| 4    | buzzer   | task_buzzer | buzzer_init   | 50ms  | 2048   | 2     |
| 5    | wifi     | task_wifi   | wifi_init     | 200ms | 8192   | 1     |
| 6    | stats    | task_stats   | stats_init    | 100ms | 4096   | 3     |
| 7    | rgb      | task_rgb    | rgb_init      | 20ms  | 3072   | 2     |

**优先级层次**: hid(6) > keyboard(5) > pose(4) > display(3) = stats(3) > buzzer(2) = rgb(2) > wifi(1)

---

## 4. 7 个队列清单

### 4.1 完整配置表 (`task_table.c:155-199`)

| 枚举值                  | 数据类型           | 容量 | 生产者      | 消费者   |
|------------------------|-------------------|------|------------|---------|
| SchedQueueKbdStats     | keyboard_event_t  | 32   | keyboard   | stats   |
| SchedQueueKbdHid       | keyboard_event_t  | 32   | keyboard   | hid     |
| SchedQueueKbdDisplay   | keyboard_event_t  | 16   | keyboard   | display |
| SchedQueuePoseDisplay  | pose_data_t       | 16   | pose       | display |
| SchedQueueWifiDisplay  | display_msg_t     | 8    | wifi       | display |
| SchedQueueBuzzerCommand| buzzer_command_t  | 8    | pose       | buzzer  |
| SchedQueueRgbCommand   | rgb_command_t     | 8    | display    | rgb     |

### 4.2 数据类型定义

**keyboard_event_t** (`components/keyboard/include/keyboard_device.h:23-27`):
```c
typedef struct {
    uint8_t row;
    uint8_t col;
    bool    pressed;   // true=按下, false=松开
} keyboard_event_t;
```

**pose_data_t** (`main/config.h:127-131`):
```c
typedef struct {
    float pitch;    // 俯仰角（度）
    float roll;     // 横滚角（度）
    float yaw;      // 偏航角（度），固定为 0
} pose_data_t;
```

**display_msg_t** (`main/config.h:134-136`):
```c
typedef struct {
    char text[64];
} display_msg_t;
```

**buzzer_command_t** (`components/buzzer/include/buzzer_device.h:45-49`):
```c
typedef struct {
    uint32_t freq_hz;       // 频率（Hz），0=静音
    uint32_t duration_ms;   // 持续时间（毫秒）
    uint8_t duty_percent;   // 音量 0~100
} buzzer_command_t;
```

**rgb_command_t** (`components/rgb/include/rgb_device.h:40-46`):
```c
typedef struct {
    rgb_effect_t effect;       // OFF/SOLID/BLINK/BREATH
    rgb_color_t color;         // {red, green, blue}
    uint8_t brightness;        // 0~255
    uint32_t period_ms;        // 闪烁/呼吸周期
    uint32_t duration_ms;      // 效果总时长，0=无限
} rgb_command_t;
```

---

## 5. 每个任务的通信角色

### 5.1 keyboard_app (生产者)

**文件**: `main/app/keyboard_app.c`

**数据流** (line 8-12 注释):
```
keyboard_scan() → keyboard_get_events() → xQueueSend(qhKeyboardHid)
                                        → xQueueSend(qhKeyboardStats)
                                        → xQueueSend(qhKeyboardDisplay)
```

**发送** (非阻塞, timeout=0, line 61-63):
- `qhKeyboardHid` — 主路径，USB HID 上报
- `qhKeyboardStats` — 副路径，WPM 统计
- `qhKeyboardDisplay` — 副路径，OLED 显示最近按键

**接收**: 无（纯生产者）

**同步调用**: `keyboard_scan()` (device 层), `keyboard_get_events()` (device 层)

---

### 5.2 hid_app (消费者 + 命令生产者)

**文件**: `main/app/hid_app.c`

**接收** (阻塞, 10ms 超时, line 251):
- `qhKeyboardHid` — keyboard_event_t

**发送** (通过 rgb_send_command, line 135/171):
- `qhRgbCommand` — 当 Fn 层激活/释放时，发送 RGB 关灯/蓝灯常亮命令

**内部状态**:
- `pressed_matrix[ROW_NUM][COL_NUM]` — 当前按下的键的状态记忆 (line 36)
- `s_fn_bindings[]` — Fn 层绑定表，定义了 Fn+键的二次功能 (line 55-65)

**数据处理**:
- 收到事件 → 更新 `pressed_matrix` → `build_hid_report()` → `effective_key_for_position()` → `hid_keyboard_report()`

**特殊通信路径** — Fn 层 RGB 反馈:
`hid_app.c` 直接 include `rgb_app.h` (line 17)，通过 `rgb_send_command()` 发送 RGB 命令。这是**跨模块头文件引用**——hid_app 不通过 display 间接发 RGB 命令，而是直接写入 `qhRgbCommand` 队列。`task_table.c` 中 `SchedQueueRgbCommand` 只标了 display 为生产者，实际上 hid 也是生产者。

**同步调用**: `hid_keyboard_report()` (device 层), `keymap_get()` (keymap.h 内联函数), `rgb_send_command()` (rgb_app.h)

---

### 5.3 display_app (消费者 + 同步读取)

**文件**: `main/app/display_app.c`

**接收** (非阻塞 drain, timeout=0, 取队列中最新的那条, line 26-61):
- `qhPoseDisplay` — pose_data_t (drain_pose_queue)
- `qhWifiDisplay` — display_msg_t (drain_wifi_queue)
- `qhKeyboardDisplay` — keyboard_event_t (drain_keyboard_queue)

**同步读取** (直接函数调用，不走队列):
- `stats_get_snapshot(&stats)` (line 89) — **这是唯一跨任务的同步通信路径！** display task 直接读 stats device 层的全局变量 `s_snapshot`，绕过 FreeRTOS 队列。

**drain 策略** (非阻塞循环读): display 刷新周期是 200ms，远慢于生产者。它用 `xQueueReceive(queue, &data, 0)` 在循环里非阻塞读到队列空，只保留最后一条有效数据。

**同步调用**: `display_printf()` (device 层), `stats_get_snapshot()` (stats device 层)

---

### 5.4 pose_app (生产者)

**文件**: `main/app/pose_app.c`

**发送** (非阻塞, timeout=0, line 138):
- `qhPoseDisplay` — pose_data_t

**接收**: 无（纯生产者）

**数据处理**:
- `pose_read_all(&raw)` → `pose_from_raw(&raw)` (atan2f 计算 pitch/roll) → `xQueueSend()`

**同步调用**: `pose_read_all()` (device 层)

---

### 5.5 buzzer_app (消费者 + 硬件执行器)

**文件**: `main/app/buzzer_app.c`

**接收** (阻塞, portMAX_DELAY, line 30):
- `qhBuzzerCommand` — buzzer_command_t

**发送**: `buzzer_send_command()` 是公开 API (line 6-14)，任何 task 都可调用。当前 task_table 标记生产者是 pose，但实际上目前只有 pose 使用。

**行为**: 收到命令 → `buzzer_start(freq, duty)` → `vTaskDelay(duration_ms)` → `buzzer_stop()`。命令中任意字段为 0 则静音。

**同步调用**: `buzzer_start()` (device 层), `buzzer_stop()` (device 层)

---

### 5.6 wifi_app (生产者 + 状态观察器)

**文件**: `main/app/wifi_app.c`

**发送** (非阻塞, timeout=0, line 14):
- `qhWifiDisplay` — display_msg_t

**接收**: 无

**行为**: 每 500ms 轮询 `wifi_get_state()`，状态变化时向 display 队列发送状态文本。

**同步调用**: `wifi_get_state()` (device 层), `wifi_get_status_text()` (device 层)

---

### 5.7 stats_app (消费者 + NVS 持久化)

**文件**: `main/app/stats_app.c`

**接收** (阻塞, 100ms 超时, line 23):
- `qhKeyboardStats` — keyboard_event_t

**发送**: 无

**行为**: 只处理按下事件 → `stats_record_key_press()` → 每 20 次按键调用 `stats_persist()` 写入 NVS。

**同步调用**: `stats_record_key_press()` (device 层), `stats_persist()` (device 层), `keymap_get()` (keymap.h)

---

### 5.8 rgb_app (消费者 + 动画引擎)

**文件**: `main/app/rgb_app.c`

**接收** (非阻塞, 20ms 超时, line 157):
- `qhRgbCommand` — rgb_command_t

**发送**: `rgb_send_command()` 是公开 API (line 132-141)，任何 task 都可调用。当前有两个已知生产者:
- display (task_table 标注)
- hid (Fn 层 RGB 反馈, hid_app.c line 135/171)

**行为**: 每 20ms tick — 检查新命令 → 启动效果 → 推进动画 (BLINK 翻灯, BREATH 呼吸渐变) → 效果到期自动关灯。

**同步调用**: `rgb_set_brightness()`, `rgb_set_color()`, `rgb_off()` (device 层)

---

## 6. 数据流向完整链路

### 6.1 键盘事件 → HID 上报 (主路径)

```
keyboard_scan()                    [device 层: 6×17 矩阵逐行扫描]
  → key_val[] bitmap 更新          [device 层: XOR 变化检测]
  → pending[] 暂存                 [device 层: 只存有变化的键]
  → keyboard_get_events()          [device 层: memcpy 给 app 层]
  → xQueueSend(qhKeyboardHid)      [非阻塞, timeout=0]
  → xQueueReceive(qhKeyboardHid)   [阻塞 10ms]
  → pressed_matrix[row][col]       [hid_app: 状态记忆更新]
  → effective_key_for_position()   [hid_app: 处理 Fn 层切换]
  → build_hid_report()             [hid_app: 遍历 6×17 矩阵组装 6KRO]
  → hid_keyboard_report()          [device 层: TinyUSB tud_hid_report()]
  → 主机收到 USB HID 报告
```

### 6.2 键盘事件 → 统计 + OLED (副路径)

```
键盘扫描 → keyboard_event_t
  ├─ xQueueSend(qhKeyboardStats)   → stats_app 记录 WPM/按键数
  └─ xQueueSend(qhKeyboardDisplay) → display_app 显示最近按键名

stats_app (消费队列):
  stats_record_key_press() → s_snapshot 更新 → NVS 持久化

display_app (消费队列 + 同步读):
  drain_keyboard_queue() → last_key 字符串
  stats_get_snapshot()   → WPM/总按键数 (同步读，不走队列)
  display_printf()       → SSD1309 OLED 刷新
```

### 6.3 姿态 → OLED 告警

```
MPU6050 传感器
  → pose_read_all()             [device 层: I2C 读 14 字节]
  → atan2f 计算 pitch/roll      [app 层: pose_from_raw()]
  → xQueueSend(qhPoseDisplay)   [非阻塞, timeout=0]
  → display_app drain
  → pose_is_abnormal()          [abs(pitch/roll) > 30度]
  → display_printf("POSE!")     [OLED 显示告警]
```

### 6.4 WiFi → OLED 状态

```
ESP-IDF WiFi 事件回调 (自动)
  → wifi_device_state_t 更新
  → task_wifi 轮询 wifi_get_state()
  → 状态变化时 xQueueSend(qhWifiDisplay)
  → display_app drain
  → display_printf("WiFi:OK" / "WiFi:.." / ...)
```

### 6.5 Fn 层 → RGB 反馈 (非标准路径)

```
hid_app 检测到 KC_FN 按下
  → set_fn_layer_rgb(ctx, true)
  → rgb_send_command(qhRgbCommand, rgb_make_solid(蓝色))
  → task_rgb 收到命令
  → rgb_set_brightness() + rgb_set_color()
  → WS2812B 灯珠亮蓝灯

Fn 层按下时匹配 fn_binding:
  → RGB_OFF / RGB_LAYER / RGB_BREATH 快捷命令
  → run_fn_action() → send_rgb_feedback()

Fn 释放:
  → set_fn_layer_rgb(ctx, false)
  → rgb_send_command(qhRgbCommand, rgb_make_off())
  → task_rgb 关灯
```

### 6.6 蜂鸣器命令 (当前仅 pose 使用)

```
pose_app 或其他 task
  → buzzer_send_command(qhBuzzerCommand, &cmd, 0)
  → task_buzzer xQueueReceive (portMAX_DELAY 阻塞)
  → buzzer_start(freq, duty)
  → vTaskDelay(duration_ms)
  → buzzer_stop()
```

---

## 7. 通信模式总结

### 7.1 通信类型

| 类型 | 方式 | 使用场景 | 数量 |
|------|------|---------|------|
| **队列-数据扇出** | xQueueSend (非阻塞) | keyboard 向 3 个消费者同时发送相同事件 | 3 条 |
| **队列-一对一** | xQueueSend → xQueueReceive | pose→display, wifi→display, stats←keyboard | 4 条 |
| **队列-命令模式** | xQueueSend (公开 API) | buzzer_command, rgb_command (多对一) | 2 条 |
| **同步函数调用** | 直接调 device 层 | stats_get_snapshot() 被 display 跨任务调用 | 1 条 |
| **同步函数调用** | 直接调 device 层 | 各 app 调自己的 device 层 (如 keyboard_scan, pose_read_all) | N 条 |

### 7.2 关键通信约定

1. **队列是唯一的跨任务通信手段** (仅有一个例外)。所有任务间数据传递通过 `xQueueSend`/`xQueueReceive`，不直接调用其他 task 的函数。

2. **唯一例外 — stats_get_snapshot()**: `display_app.c:89` 直接调用 `stats_get_snapshot()` 读取 stats device 层的 `s_snapshot` 全局变量。这是同步读，没有互斥锁保护。由于 display 只是读而不写，且 stats_app 对 `s_snapshot` 的写入是原子的单次赋值 (`s_snapshot.last_key = ...`)，不会出现撕裂读。

3. **生产者非阻塞，消费者阻塞**: 所有 `xQueueSend` 的 timeout 都是 0（非阻塞），队列满则丢弃。消费者用 `xQueueReceive` 阻塞等待（10ms 或 portMAX_DELAY），避免 busy-wait。

4. **display 的 drain 策略**: display 刷新周期 200ms，远慢于生产者。它用非阻塞 `xQueueReceive` 循环读到队列空，只保留最后一条有效值——这是"取最新值"语义，而非"逐条处理"。

5. **命令模式的公开 API**: `buzzer_send_command()` 和 `rgb_send_command()` 是两个公开函数，设计意图是多对一通信（多 producer → 单一 consumer task）。`task_table.c` 中标注的生产者只是初始化时的参考，实际任何 task 都可以调用这两个函数。

6. **rgb 队列的实际多生产者**: `task_table.c` 标注 `qhRgbCommand` 的生产者是 display (TASK_IDX_DISPLAY)，但 `hid_app.c` 也直接调用 `rgb_send_command()` 发送 Fn 层的 RGB 反馈。实际存在两个生产者。

7. **buzzer 队列目前没有活跃生产者**: `task_table.c` 标注 `qhBuzzerCommand` 的生产者是 pose (TASK_IDX_POSE)，但 `pose_app.c` 实际上**没有**调用 `buzzer_send_command()`。buzzer 队列当前只有配置但没有发数据的代码。

8. **app 层不能互相 include 头文件** (设计原则): `bsp_system.h` (line 27-31) 注释明确说明——只 include device 层头文件，故意不 include `*_app.h`，迫使 app 模块通过 FreeRTOS 队列通信而非直接 task-to-task 调用。例外：`hid_app.c` include 了 `rgb_app.h` 以使用 `rgb_send_command()`——这是通过队列的命令 API，不是直接调用 `task_rgb()`。

### 7.3 任务间通信矩阵

```
            keyboard  hid   display  pose  buzzer  wifi  stats  rgb
keyboard       -       Q→     Q→      -      -      -     Q→     -
hid            -       -      -       -      -      -     -     Q→(cmd)
display        -       -      -      Q←     -     Q←    sync←   -
pose           -       -      Q→      -      -      -     -     -
buzzer         -       -      -       -      -      -     -     -
wifi           -       -      Q→      -      -      -     -     -
stats          -       -      -       -      -      -     -     -
rgb            -       -      -       -      -      -     -     -

Q→ = xQueueSend (生产者)
Q← = xQueueReceive (消费者)
sync← = 同步函数调用 (stats_get_snapshot)
cmd = 命令 API 调用 (rgb_send_command / buzzer_send_command)
```

### 7.4 调度框架模式

**声明式配置**: taskTable[] 和 queueTable[] 是静态数组，添加新模块只需加一行。对标 STM32 裸机的 `scheduler[]` 数组模式。

**队列创建 — 枚举到字段的映射**: `scheduler.c:48-57` 的 `queueSlots[]` 使用 C99 指定初始化器 `[SchedQueueKbdStats] = &s_stCtx.qhKeyboardStats` 建立枚举值到结构体字段地址的映射表，实现 `for (i = 0; i < QUEUE_COUNT; i++) *queueSlots[i] = xQueueCreate(...)` 的声明式创建。

**统一参数传递**: 所有 task 收到同一个 `&s_stCtx` 指针。每个 task 自行取用需要的队列句柄，其它句柄忽略。这避免了为每个 task 构造不同的参数结构体。

---

## 8. 关键代码片段引用

| 功能 | 文件 | 行号 |
|------|------|------|
| 调度器入口 | `main/main.c` | 33-34 |
| taskTable 定义 | `main/task_table.c` | 80-145 |
| queueTable 定义 | `main/task_table.c` | 156-199 |
| queueSlots 映射 | `components/scheduler/scheduler.c` | 48-57 |
| vSchedInit 队列创建 | `components/scheduler/scheduler.c` | 60-77 |
| vSchedStart 任务创建 | `components/scheduler/scheduler.c` | 99-122 |
| 上下文结构体 | `main/config.h` | 148-156 |
| 队列ID枚举 | `main/config.h` | 164-173 |
| keyboard 扇出 | `main/app/keyboard_app.c` | 61-63 |
| hid 队列消费 | `main/app/hid_app.c` | 251 |
| hid → RGB 命令 | `main/app/hid_app.c` | 111-136, 156-172 |
| display drain 策略 | `main/app/display_app.c` | 26-61 |
| display → stats 同步读 | `main/app/display_app.c` | 89 |
| stats 队列消费 | `main/app/stats_app.c` | 23-24, 32-33 |
| buzzer 公开 API | `main/app/buzzer_app.c` | 6-14 |
| rgb 公开 API | `main/app/rgb_app.c` | 132-141 |
| bsp_system.h 设计意图 | `main/bsp_system.h` | 27-31 |
| keyboard_event_t 定义 | `components/keyboard/include/keyboard_device.h` | 23-27 |
| stats_device 全局变量 | `components/stats/stats_device.c` | 12-13 |

---

## 9. 注意事项 / 潜在问题

1. **stats_get_snapshot 无并发保护**: display task 和 stats task 优先级相同 (都是 3)，在单核上不会同时执行，但在双核 ESP32 上如果分配到不同核，`s_snapshot` 的并发访问没有互斥锁。当前由于 display 只读不写且写入是单次赋值，风险较低，但未来如果 stats_snapshot_t 扩展为多字段非原子更新，需要加锁。

2. **buzzer 队列无实际生产者**: `task_table.c` 标记 pose 是生产者，但 `pose_app.c` 中找不到 `buzzer_send_command` 调用。buzzer 功能目前无法被触发。

3. **rgb 队列生产者标注不完整**: `task_table.c` 中 `SchedQueueRgbCommand.iTaskA = TASK_IDX_DISPLAY`，但实际上 `hid_app.c` 也向该队列发送数据。`task_table.c` 中的 iTaskA/iTaskB 只起文档作用——调度器不依赖它们来路由数据。

4. **hid_app 跨模块 include rgb_app.h**: 违反了 `bsp_system.h` 的设计意图（app 层不互相 include），但实际上是通过命令 API 通信而非直接调用 task 函数，语义上是安全的。

5. **keyboard 队列扇出使用同一数据指针的拷贝**: `keyboard_app.c:61-63` 三次 `xQueueSend` 传入同一个 `&events[i]`，FreeRTOS 的 `xQueueSend` 内部会 memcpy，所以是安全的。
