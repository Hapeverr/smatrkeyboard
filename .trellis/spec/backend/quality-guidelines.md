# Quality Guidelines

> SmartKB 固件工程的代码质量规范（ESP-IDF + FreeRTOS）

---

## Overview

所有代码变更必须遵循以下规则。违反必循模式的 PR 必须修正后才能合入。

---

## Forbidden Patterns

### 禁止：单文件混放 init 和 task

```
// DON'T — keyboard.c 同时包含硬件初始化和 FreeRTOS 任务
void keyboard_init(void) { ... }
void task_keyboard(void *pvParameters) { ... }
```

**原因**：破坏 device/app 分层，设备层不应感知 FreeRTOS。
**正确做法**：`keyboard_init()` 放 `components/keyboard/keyboard_device.c`，`task_keyboard()` 放 `main/app/keyboard_app.c`。

### 禁止：组件内创建私有 Kconfig

```
// DON'T — components/<module>/Kconfig
```

**原因**：全局配置统一在 `main/config.h`，Kconfig 碎片化导致配置散落各处难追踪。
**正确做法**：所有可配参数（引脚、地址、栈大小）定义在 `main/config.h`。

### 禁止：硬编码引脚或地址

```
// DON'T
#define SDA_PIN 38
```

**原因**：硬件变更时需要在多处修改，极易遗漏。
**正确做法**：全部通过 `config.h` 宏引用（如 `I2C0_SDA_PIN`）。

### 禁止：头文件放在组件根目录

```
// DON'T
components/keyboard/keyboard_device.h
```

**原因**：不符合 ESP-IDF 组件规范（`include/` 为 PUBLIC include path）。
**正确做法**：头文件放入 `components/<module>/include/<module>_device.h`。

---

## Required Patterns

### 必循：device/app 双层拆分

每个外设模块必须拆为两个文件：

| 层 | 文件 | 职责 |
|----|------|------|
| Device | `components/<name>/<name>_device.c` | `_init()` + GPIO 读写/扫描（硬件操作，不感知 FreeRTOS） |
| App | `main/app/<name>_app.c` | `task_<name>()` FreeRTOS 任务 |

### 必循：CMakeLists.txt 模板

Component CMakeLists 必须包含：
```cmake
idf_component_register(
    SRCS        "<name>_device.c"
    INCLUDE_DIRS "include"
    ...
)
target_include_directories(${COMPONENT_LIB} PRIVATE ${CMAKE_SOURCE_DIR}/main)
```

main CMakeLists 必须包含：
```cmake
INCLUDE_DIRS "." "app"
```
并将所有 `app/<name>_app.c` 列入 `SRCS`。

### 必循：Include guard 格式

```c
#ifndef SMARTKB_<MODULE>_<LAYER>_H
#define SMARTKB_<MODULE>_<LAYER>_H
// ...
#endif /* SMARTKB_<MODULE>_<LAYER>_H */
```

示例：`SMARTKB_KEYBOARD_DEVICE_H`、`SMARTKB_DISPLAY_APP_H`

### 必循：App aggregate include pattern

SmartKB uses a `bsp_system.h` aggregate header for app-layer learning convenience, but keeps FreeRTOS task boundaries explicit.

```c
// main/app/keyboard_app.c
#include "keyboard_app.h"

void task_keyboard(void *pvParameters)
{
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
    // Send cross-app data through ctx->qhXxx queues.
}
```

```c
// main/app/keyboard_app.h
#ifndef SMARTKB_KEYBOARD_APP_H
#define SMARTKB_KEYBOARD_APP_H

#include "bsp_system.h"

void task_keyboard(void *pvParameters);

#endif /* SMARTKB_KEYBOARD_APP_H */
```

```c
// main/bsp_system.h
#include "config.h"
#include "scheduler.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"
#include "keyboard_device.h"
#include "hid_device.h"
```

Rules:
- `*_app.c` includes only its own `*_app.h` by default.
- `*_app.h` includes `bsp_system.h`.
- `bsp_system.h` includes common framework headers and device headers.
- `bsp_system.h` does not include `*_app.h`.
- App modules do not call other `task_*()` functions directly; use FreeRTOS queues for cross-app communication.

Why: this preserves the single-include experience from the STM32 project while preventing bare-metal-style app coupling in FreeRTOS.

### 必循：添加新模块的步骤

1. 创建 `components/<name>/<name>_device.c` + `include/<name>_device.h`（硬件初始化 `_init()`）
2. 创建 `main/app/<name>_app.c` + `<name>_app.h`（FreeRTOS 任务函数 `task_<name>()`）
3. 编写 component `CMakeLists.txt`（参考模板）
4. 在 `main/CMakeLists.txt` 的 `SRCS` 中添加 `app/<name>_app.c`
5. 在 `main/CMakeLists.txt` 的 `REQUIRES` 中添加组件名
6. 在 `main/task_table.c` 中：
   - `taskTable[]` 加一行（`.pcName` / `.pfnTask` / `.pfnInit` / `.ulPeriodMs` / `.ulStackSize` / `.ucPriority`）
   - 如需跨模块通信：`queueTable[]` 加一行（`.ulItemSize` / `.ulMaxItems` / `.iTaskA` / `.iTaskB`）
   - 如果是新队列：在 `config.h` 的 `stSchedCtxTdf` 添加 `QueueHandle_t` 字段 + `emSchedQueueIdTdf` 添加枚举值
7. 在 `main/config.h` 中添加模块相关配置宏
8. 运行 `idf.py build` 验证零错误

> **注意**：步骤 6 是调度器引入后的新方式。`main.c` 不再手动调用 `_init()` 或 `xTaskCreate()` — 调度器自动读取配置表完成。

---

## Scheduler Framework

### 必循：通过配置表注册任务和队列

SmartKB 使用声明式配置表驱动 FreeRTOS 任务调度。**`main.c` 不直接调用 `xTaskCreate` 或 `xQueueCreate`** — 全部由 `components/scheduler/` 读取 `task_table.c` 自动完成。

### API Contract

```c
// scheduler.h — 公开 API
void vSchedInit(stSchedTaskCfgTdf *pstTasks, uint8_t ucTaskCount,
                stSchedQueueCfgTdf *pstQueues, uint8_t ucQueueCount);
void vSchedStart(void);
stSchedCtxTdf *pstSchedGetCtx(void);
```

| 函数 | 调用时机 | 职责 |
|------|----------|------|
| `vSchedInit` | `app_main` 中，框架初始化之后 | Phase 1: 创建所有 Queue → Phase 2: 按表序调用所有 `_init()` |
| `vSchedStart` | `vSchedInit` 之后 | 遍历 `taskTable[]`，逐一 `xTaskCreate` |
| `pstSchedGetCtx` | 非 task 代码需要访问队列时 | 返回 `&s_stCtx`（因 `static` 修饰，外部不可直接访问） |

### 配置表格式

**taskTable[]** — 任务定义：

```c
stSchedTaskCfgTdf taskTable[] = {
    {
        .pcName      = "keyboard",       // FreeRTOS 任务名（调试用）
        .pfnTask     = task_keyboard,    // 任务函数指针
        .pfnInit     = keyboard_init,    // 硬件初始化（无需则 NULL）
        .ulPeriodMs  = 50,               // 任务周期（ms，预留，调度器未用）
        .ulStackSize = 4096,             // FreeRTOS 栈大小（字节）
        .ucPriority  = 5,                // FreeRTOS 优先级（越大越高）
    },
    // ...
};
```

**queueTable[]** — 队列定义：

```c
stSchedQueueCfgTdf queueTable[] = {
    [SchedQueueKbdStats] = {             // 用枚举值显式指定索引
        .ulItemSize = sizeof(keyboard_event_t),
        .ulMaxItems = 32,
        .iTaskA     = TASK_IDX_KEYBOARD, // 生产者索引（当前仅文档用途）
        .iTaskB     = TASK_IDX_STATS,    // 消费者索引（当前仅文档用途）
    },
    // ...
};
```

> **注意**：`queueTable[]` 用 C99 指定初始化器 `[SchedQueueXxx] =` 强制索引对齐，因为 `scheduler.c` 中 `queueSlots[]` 映射表靠同一索引把队列句柄写入 `stSchedCtxTdf` 的正确字段。**顺序不能错。**

### 新增队列的完整步骤

当新模块需要跨 task 通信时，需要改 **3 处**：

1. `config.h` — `stSchedCtxTdf` 加 `QueueHandle_t qhXxx;` 字段 + `emSchedQueueIdTdf` 加枚举值
2. `scheduler.c` — `queueSlots[]` 加一行 `[SchedQueueXxx] = &s_stCtx.qhXxx`
3. `task_table.c` — `queueTable[]` 加一行 `[SchedQueueXxx] = { ... }`

> `QUEUE_COUNT = sizeof(queueTable) / sizeof(...)` 自动计算，不用手动改数字。

### 必循：scheduler 对配置表做 fail-fast 校验

调度器是 task/queue 配置表的运行期边界，不能只依赖人工同步。`vSchedInit()` / `vSchedStart()` 必须尽早暴露配置错误：

| 校验点 | 目的 |
|------|------|
| `pstQueues != NULL || ucQueueCount == 0` | 防止传入队列数量但没有队列表 |
| `ucQueueCount <= SchedQueueMax` | 防止 `queueTable[]` 超出 `emSchedQueueIdTdf` 边界 |
| `sizeof(queueSlots) / sizeof(queueSlots[0]) == SchedQueueMax` | 防止新增队列枚举但忘记扩展映射表 |
| `queueSlots[i] != NULL` | 防止某个队列句柄没有写入 `stSchedCtxTdf` 字段 |
| `ulMaxItems > 0 && ulItemSize > 0` | 防止创建无效队列 |
| `pcName != NULL && pfnTask != NULL && ulStackSize > 0` | 防止创建无效 task |
| `xQueueCreate()` / `xTaskCreate()` 返回值 | 低内存或配置错误时记录日志并 fail-fast |

**原因**：队列配置跨 `config.h`、`scheduler.c`、`task_table.c` 三处文件。编译器无法自动证明三处完全同步，运行期校验可以把“空队列句柄”“任务创建失败”这类隐蔽问题提前变成明确错误。

**示例**：

```c
assert(sizeof(queueSlots) / sizeof(queueSlots[0]) == SchedQueueMax);
assert(queueSlots[i] != NULL);

QueueHandle_t qh = xQueueCreate(cfg->ulMaxItems, cfg->ulItemSize);
if (qh == NULL) {
    ESP_LOGE(TAG, "queue create failed");
    assert(qh != NULL);
}
```

### 任务函数签名约定

```c
void task_keyboard(void *pvParameters) {
    stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;  // 还原类型
    // ctx->qhKeyboardStats  — 收发队列消息
    // ctx->qhKeyboardHid
    while (1) {
        // ... 业务逻辑 ...
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}
```

**关键**：所有 task 收到的 `pvParameters` 都是同一个 `&s_stCtx`（见下文），各 task 按需取用自己的队列句柄。

### 模式：`(void *)&s_stCtx` 打包传参

FreeRTOS 的 `xTaskCreate` 只允许传一个 `void *` 参数，但 task 需要多个队列句柄。标准做法：

**封装**：把所有队列句柄塞进一个结构体 → 取地址 → 强转 `(void *)` 传入
**还原**：task 函数内 `(stSchedCtxTdf *)pvParameters` 强转回来 → `ctx->qhXxx` 取值

```c
// 传：vSchedStart 内部
xTaskCreate(..., (void *)&s_stCtx, ...);

// 接：task 函数内
stSchedCtxTdf *ctx = (stSchedCtxTdf *)pvParameters;
```

`(void *)` / `(stSchedCtxTdf *)` 不产生机器码，只是告诉编译器"这个地址上是什么类型"。

### 数据流全景

```
main.c                    scheduler.c               task_table.c
───────                   ────────────              ─────────────
scheduler_init()  ──→   保存配置指针
                         xQueueCreate ×5  ──→      读 queueTable[].ulItemSize/ulMaxItems
                         *queueSlots[i] = qh  ──→  填 s_stCtx 各字段
                         调所有 pfnInit()   ──→      读 taskTable[].pfnInit

scheduler_start() ──→    xTaskCreate ×7    ──→      读 taskTable[] 全部字段
                         (void *)&s_stCtx  ──→      task 函数收到 ctx
```

### Common Mistakes

#### CMake REQUIRES 组件名 ≠ 头文件名

**症状**：`Failed to resolve component 'esp_log' required by component 'xxx': unknown name`

**原因**：CMake 里的组件名和 `#include` 的头文件名不一样！

| 头文件 | CMake REQUIRES 组件名 |
|--------|----------------------|
| `#include "esp_log.h"` | `log` |
| `#include "freertos/FreeRTOS.h"` | `freertos` |
| `#include "driver/gpio.h"` | `driver` |
| `#include "esp_err.h"` | `esp_common` |

**预防**：写 `REQUIRES` 时对着现有 component 的 CMakeLists.txt 抄，别自己猜。

#### 新增队列但忘了加 queueSlots 映射

**症状**：编译通过，运行时空队列句柄（NULL pointer dereference）。

**原因**：`config.h` 和 `task_table.c` 都加了，但 `scheduler.c` 的 `queueSlots[]` 没加。`xQueueCreate` 创建的句柄无处写入。

**预防**：加队列时搜索 `queueSlots` 确认映射表项数 = 队列数。

#### 忘记更新 stSchedCtxTdf

**症状**：编译报错 `'stSchedCtxTdf' has no member named 'qhXxx'`。

**原因**：`queueSlots[]` 引用了 `&s_stCtx.qhXxx`，但结构体定义在 `config.h` 中还没加这个字段。

**预防**：改 `config.h` → 改 `scheduler.c` → 改 `task_table.c`，按这个顺序。

## Input Driver Pattern

### 必循：矩阵扫描驱动放在 device 层

键盘矩阵扫描（逐行拉低 → 读列）是 **GPIO 硬件操作**，不是业务逻辑。必须放在 `components/<name>/<name>_device.c`。

```c
// 标准 API 三元组：
void keyboard_init(void);                                   // GPIO 初始化
void keyboard_scan(void);                                   // 一次全矩阵扫描
uint8_t keyboard_get_events(keyboard_event_t *events, ...); // 取检测结果
```

app 层 task 只需 5ms 循环调用上述 API，然后 `xQueueSend` 发事件。

### 必循：XOR 位运算检测按键变化（间隔消抖）

**消抖策略**：扫描间隔（5ms）超过机械抖动时间（~2ms），**不需要**逐键计数器。下次扫描时电平已稳定。

**检测算法**（STM32 同款）：
```c
// key_val[r] = 当前行 16 列 bitmap（bit=1 表示按下）
uint16_t changed  = key_val[r] ^ key_old[r];     // 哪些位变了
uint16_t pressed  = key_val[r] & changed;        // 0→1 = 按下
uint16_t released = (~key_val[r]) & changed;     // 1→0 = 释放
key_old[r] = key_val[r];
```

| 概念 | 含义 |
|------|------|
| `key_val` | 本次扫描结果（16-bit bitmap，每列一位） |
| `key_old` | 上次扫描快照 |
| `pressed` | 本次新按下的键（之前为 0，现在为 1） |
| `released` | 本次新释放的键（之前为 1，现在为 0） |

### Design Decision：行推挽输出 + 列输入上拉

**行引脚 — 推挽输出 (`GPIO_MODE_OUTPUT`)**：

推挽输出能主动输出高/低电平，驱动能力强。扫描时每行依次拉低，其余行保持高电平。
即使外部电路接了上拉/下拉电阻，推挽输出也能"打赢"，硬件兼容性最好。
**不需要与硬件队友确认行引脚的默认电平。**

**列引脚 — 输入 + 内部上拉 (`GPIO_MODE_INPUT` + `GPIO_PULLUP_ENABLE`)**：

上拉电阻（~45kΩ 内部）确保无按键时列读到确定的高电平（不悬空）。
按键按下时行拉低把列拽下去 → 读到低电平 = 检测到按下。

> **⚠️ 硬件对齐点**：列是输入模式，只能读电平。如果队友在列线外接了**下拉电阻**，
> 内部上拉和外部下拉会打架（分压导致电平不确定）。此时需替换为
> `GPIO_PULLDOWN_ENABLE` 并翻转扫描逻辑（按下时读到高电平）。
>
> **确认方法**：问队友「列线默认是高电平还是低电平？」→ 高电平 = 代码不变。

### Gotcha：`1ULL` vs `1` — GPIO 掩码用 64 位

`gpio_config_t.pin_bit_mask` 是 64 位（`uint64_t`），bit N=1 表示选中 GPIO_NUM_N。
ESP32-S3 的 GPIO 号可达 48。

```
// ❌ 错误：1 是 32 位 int，GPIO ≥ 32 时移位溢出
pin_bit_mask |= (1 << gpio);       // GPIO_NUM_40 → bit 跑到 32 位外面去了

// ✅ 正确：1ULL = unsigned long long (64 位)
pin_bit_mask |= (1ULL << gpio);    // GPIO_NUM_40 → 稳稳落在 bit40
```

**症状**：GPIO 号 < 32 时一切正常，≥ 32 时引脚神秘地不工作。
**预防**：所有 GPIO 掩码操作一律用 `1ULL`，零成本防御。

### Gotcha：`|=` vs `=` — bitmap 循环构建

在 `for` 循环中逐位拼 bitmap 时，必须用 `|=`（或等于），不能用 `=`（赋值）。

```
// ❌ 错误：每次循环覆盖上一次结果
for (int c = 0; c < COL_NUM; c++) {
    if (读到了) {
        key_val[r] = (1 << c);     // 只有最后一个列被记住！
    }
}

// ✅ 正确：|= 只把当前 bit 点亮，不动别人
for (int c = 0; c < COL_NUM; c++) {
    if (读到了) {
        key_val[r] |= (1 << c);    // 每次新增一位，旧的不丢
    }
}
```

读 bitmap 时的对称操作：`|= (1<<c)` 写入，`& (1<<c)` 读出。

### 必循：设备特定类型定义在 device 头文件

`keyboard_event_t`、`pose_data_t` 等模块专属类型定义在该模块的 device 头文件（如 `keyboard_device.h`），**不放 `config.h`**。

`config.h` 只放**跨模块共享**的类型（如队列数据结构 `stSchedCtxTdf`）和硬件宏。

---

- 每次重构或新增模块后：`idf.py build` 必须零错误零警告
- 引脚/地址变更后：只需改 `main/config.h`，build 通过即验证
- 新模块 stub 必须能在 task 启动时打印 `ESP_LOGI` 日志

---

## Code Review Checklist

- [ ] 是否遵循 device/app 分层？
- [ ] 文件名是否符合 `_device` / `_app` 命名规范？
- [ ] 头文件是否在 `include/` 子目录？
- [ ] 是否存在私有 Kconfig？
- [ ] 是否存在硬编码引脚/地址？
- [ ] CMakeLists.txt 是否包含 `target_include_directories`？
- [ ] main/CMakeLists 的 SRCS 和 REQUIRES 是否已更新？
- [ ] 新模块是否通过 `taskTable[]` / `queueTable[]` 注册（而非直接改 `main.c`）？
- [ ] 新队列是否在 `stSchedCtxTdf` 和 `emSchedQueueIdTdf` 中同步添加？
- [ ] CMake REQUIRES 组件名是否正确（`log` 而非 `esp_log`）？
- [ ] 设备特定类型（如 `keyboard_event_t`）是否定义在 device 头文件而非 `config.h`？
- [ ] App `.c` 是否默认只 include 自己的 `*_app.h`？
- [ ] App `.h` 是否 include `bsp_system.h`？
- [ ] `bsp_system.h` 是否避免 include `*_app.h`？
- [ ] App 间通信是否走 FreeRTOS queue，而不是直接调用其他 `task_*()`？
- [ ] 输入驱动是否使用 XOR 检测 + 间隔消抖（不逐键计数）？
- [ ] GPIO 掩码是否使用 `1ULL`（而非 `1`）防止高位溢出？
- [ ] bitmap 循环构建是否使用 `|=`（而非 `=`）防止覆盖？
- [ ] `idf.py build` 是否零错误通过？
