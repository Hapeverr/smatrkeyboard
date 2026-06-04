# SmartKB 任务调度器框架搭建

> **⚠️ 当前状态 (2026-05-30)**：代码已全部写完并通过 `idf.py build`。
> 这是用户的 **学习任务**，不是开发任务——正在逐模块阅读理解调度器代码。
> **下次回来请直接进入"教学模式"**：询问学到哪了、接着逐段讲解代码。
> 不要派 implement/check sub-agent，不要重写任何代码文件。

## Goal

以用户熟悉的 STM32 声明式任务表风格为基础，用 FreeRTOS 原生抢占式调度替代裸机协作式轮询，为 SmartKB 搭建一个「一张表看清全局」的任务调度框架。

## Decision (ADR-lite)

**Context**: 用户喜欢 STM32 静态任务表的声明式风格，但 ESP32 上需要完整 FreeRTOS 抢占式调度。
**Decision**: 声明式配置表 + FreeRTOS 原生任务。配置表定义每个 task 的属性，调度器自动 `xTaskCreate`。
**Consequences**: 保留裸机风格的可读性，底层是真正的抢占式多任务。

| 子决策 | 选择 |
|--------|------|
| 任务间通信 | FreeRTOS Queue（调度器自动创建+传递） |
| 硬件初始化 | 收进配置表（`.init_fn` 字段） |
| 调度器位置 | `components/scheduler/`（可复用组件） |
| 配置表位置 | `main/task_table.c`（项目专属数据） |
| main.c 角色 | 仅框架初始化（NVS/Netif/EventLoop） |

## Requirements

### 1. 调度器组件 (`components/scheduler/`)

```c
// scheduler.h — 公开 API

typedef struct {
    const char *name;              // FreeRTOS task 名称
    void (*task_fn)(void *);       // task 函数指针
    void (*init_fn)(void);         // 硬件初始化（可为 NULL）
    uint32_t period_ms;            // 任务周期 (ms)
    uint32_t stack_size;           // 栈大小 (bytes)
    UBaseType_t priority;          // FreeRTOS 优先级
} smartkb_task_config_t;

typedef struct {
    uint32_t item_size;            // 每个元素大小
    uint32_t max_items;            // 队列长度
    int task_a;                    // 生产者 task 在任务表中的索引
    int task_b;                    // 消费者 task 在任务表中的索引
} smartkb_queue_config_t;

void scheduler_init(smartkb_task_config_t *tasks, uint8_t task_count,
                    smartkb_queue_config_t *queues, uint8_t queue_count);
void scheduler_start(void);        // 创建所有 task（调用 _init 之后）
```

### 2. 配置表 (`main/task_table.c`)

```c
// 风格：跟你的 STM32 scheduler[] 一样，只是字段更多
smartkb_task_config_t task_table[] = {
    {.name = "keyboard",  .task_fn = task_keyboard,  .init_fn = keyboard_init,
     .period_ms = 50,     .stack_size = 4096,        .priority = 5},
    {.name = "display",   .task_fn = task_display,   .init_fn = display_init,
     .period_ms = 100,    .stack_size = 4096,        .priority = 3},
    // ... 其余 5 个模块同理
};

smartkb_queue_config_t queue_table[] = {
    {.item_size = sizeof(keyboard_event_t), .max_items = 32, .task_a = 0, .task_b = 5},  // kbd→stats
    {.item_size = sizeof(keyboard_event_t), .max_items = 32, .task_a = 0, .task_b = 3},  // kbd→hid
    // ...
};
```

### 3. main.c 简化

```c
void app_main(void) {
    nvs_flash_init();           // 框架初始化
    esp_netif_init();
    esp_event_loop_create_default();

    scheduler_init(task_table, TASK_COUNT, queue_table, QUEUE_COUNT);
    scheduler_start();          // 自动调 init → 创建 task → 分配 queue
    // 没了。30 行 main.c，全局一目了然。
}
```

### 4. 任务函数签名

与 STM32 的 `void led_proc(void)` 不同，FreeRTOS task 收到的是 Queue 句柄：

```c
void task_keyboard(void *pvParameters) {
    task_context_t *ctx = (task_context_t *)pvParameters;
    while (1) {
        // ctx->q_keyboard_stats, ctx->q_keyboard_hid, ...
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}
```

## Acceptance Criteria

- [ ] `components/scheduler/scheduler.c/h` 存在，API 如上
- [ ] `main/task_table.c` 定义 7 个 task + 对应 queue
- [ ] `main.c` 不再手动调 `xTaskCreate` / `xQueueCreate` / `_init()`
- [ ] 每个 task 通过 `task_context_t` 收到自己的 queue
- [ ] `idf.py build` 零错误零警告
- [ ] 7 个 task 启动后各自打印 `ESP_LOGI` 日志

## Out of Scope

- 动态任务增删（仅静态表）
- Queue 以外的 IPC（Mutex、Semaphore、EventGroup 暂不封装）
- 任务运行状态监控/看门狗

## Technical Notes

- 参考：STM32 调度器 `D:\keil5project\STM32_Test\16zhenti\APP\scheduler.c`
- 参考：esp-iot-solution `keyboard_button` 组件（内部 gptimer + task 模式）
- `config.h` 中的栈大小/优先级宏移至 `task_table.c` 或由 task_table 引用
