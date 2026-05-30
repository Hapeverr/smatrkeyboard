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
| Device | `components/<name>/<name>_device.c` | `_init()` 纯硬件初始化 |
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

### 必循：添加新模块的步骤

1. 创建 `components/<name>/<name>_device.c` + `include/<name>_device.h`
2. 创建 `main/app/<name>_app.c` + `<name>_app.h`
3. 编写 component `CMakeLists.txt`（参考模板）
4. 在 `main/CMakeLists.txt` 的 `SRCS` 中添加 `app/<name>_app.c`
5. 在 `main/CMakeLists.txt` 的 `REQUIRES` 中添加组件名
6. 在 `main/main.c` 中 include device + app 头文件，调用 `_init()` + `xTaskCreate()`
7. 在 `main/config.h` 中添加模块相关配置宏
8. 运行 `idf.py build` 验证零错误

---

## Testing Requirements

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
- [ ] `idf.py build` 是否零错误通过？
