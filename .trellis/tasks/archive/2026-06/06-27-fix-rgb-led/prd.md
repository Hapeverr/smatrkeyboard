# PRD: RGB LED 默认行为修正 + 颜色切换/亮度调节快捷键

**日期**: 2026-06-27
**分支**: `fix-rgb-led`
**状态**: planning

---

## 1. 用户需求（原话）

1. 默认上电改成粉灯，亮度 20%
2. Fn + 一个没用过的键 → 循环切换灯光颜色（固定几种）
3. Fn + 加号(+) → 亮度增加
4. Fn + 减号(-) → 亮度减少

---

## 2. 现状分析

### 2.1 上电测试 (`rgb_device.c:32-36`)

```c
#define SMARTKB_RGB_BOOT_TEST 1  // config.h:114
```

当前行为：`rgb_init()` 末尾亮红灯，亮度 `RGB_DEFAULT_BRIGHTNESS` (13/255 ≈ 5%)。
用户期望：粉灯 (255,0,128)，亮度 20% (≈51/255)。

### 2.2 RGB_LED_COUNT 可疑 (`config.h:106`)

```c
#define RGB_LED_COUNT (ROW_NUM * COL_NUM)  // = 6 × 17 = 102
```

灯珠数量被绑在键盘矩阵尺寸上，102 颗 WS2812B 大概率不对。实际硬件如果是 1 颗（spec 写的是 "onboard RGB LED"），RMT 驱动每帧要多传 101 颗的无效数据，浪费内存和时序。（**需要确认实际灯珠数**）

### 2.3 Fn 指示灯机制与用户 RGB 命令打架（核心 bug）

两个系统同时在操作 RGB LED，互相覆盖：

| 系统 | 位置 | 做什么 |
|------|------|--------|
| **Fn 指示灯** | `hid_app.c:set_fn_layer_rgb()` | Fn 按下→发蓝色常亮；Fn 松开→发关灯 |
| **RGB 动作回调** | `fn_actions.c:apply_rgb_state()` | Fn+4 切颜色、Fn+F11/F12 调亮度等，维护自己的共享状态 |

**冲突时间线**（解释了"松手灯灭"和"切换不动"）：

```
① 按 Fn         → set_fn_layer_rgb 发蓝色
② 按 Fn+4       → fn_action_color_cycle 发下一个颜色（比如红色）
③ 松 Fn         → s_fn_action_since_press=true，不灭灯 ✓（红灯保留）
④ 再按 Fn       → set_fn_layer_rgb 又发蓝色！✗（红灯被覆盖）
```

每次按 Fn 都会强制发蓝色，覆盖用户刚选的颜色。

**Fn+T 后"切换不动"的原因**：进入翻译模式后，键盘事件处理可能被截断（参见 Session 27 "removed keyboard capture during translate mode"），Fn+4 的按键事件根本没到达 `hid_app` 的处理循环。

### 2.4 现有 Fn 快捷键占用情况

| 快捷键 | 绑定位置 | 功能 |
|--------|----------|------|
| Fn+1 | (1,1) | 关灯 |
| Fn+2 | (1,2) | 蓝色常亮 |
| Fn+3 | (1,3) | 绿色呼吸 |
| Fn+4 | (1,4) | 颜色轮换（8 色） |
| Fn+8 | (1,8) | 效果循环 |
| Fn+F11 | (0,11) | 增亮 |
| Fn+F12 | (0,12) | 减暗 |
| Fn+9 | (1,9) | prompt1 |
| Fn+0 | (1,10) | prompt2 |
| Fn+F10 | (0,10) | prompt3 |
| Fn+C | (4,3) | 剪贴板翻译 |
| Fn+T | (2,5) | 翻译模式 |

**Fn+加号(+) 和 Fn+减号(-)** 目前未被占用（键位在 row 1, col 11/12），可以直接绑定。

---

## 3. 修复计划

### Step 1: 改上电测试 → 粉灯 20%

- 文件：`components/rgb/rgb_device.c`
- 改动：`rgb_set_rgb(255, 0, 128)` 替换 `rgb_set_rgb(255, 0, 0)`，亮度用 `51`（20%）

### Step 2: 修复 RGB_LED_COUNT（待确认硬件）

- 如果实际 1 颗：`#define RGB_LED_COUNT 1`
- 问用户确认

### Step 3: 彻底解决 Fn 指示灯与用户命令冲突

**方案**：去掉 `set_fn_layer_rgb()`，Fn 键本身不再操作 RGB 灯。

- 修改 `hid_app.c`：Fn 按下/松开不再发 RGB 命令
- RGB 灯完全由 `fn_actions.c` 的命令回调控制
- 好处：不再有两个系统抢灯，用户颜色不会被覆盖

### Step 4: 重新绑定快捷键

- **Fn+Plus (1,11) → 亮度 +1 档**
- **Fn+Minus (1,12) → 亮度 -1 档**
- **Fn+F11 / Fn+F12 → 移除亮度绑定**（或保留备用）
- 颜色轮换保留 Fn+4（用户说"没用过的键"，但 Fn+4 已在用；**可换到 Fn+5** 如果用户要全新的键）

### Step 5: 可选 — 翻译模式下允许 RGB 切换

- 如果是 translate mode 截断了键盘事件，需要确认是否需要放开

---

## 4. 待用户确认

1. **实际硬件上 RGB LED 有几颗？**（1 颗？还是整条灯带？）
2. **颜色轮换键**：Fn+4 行不行，还是想换到别的键（比如 Fn+5）？
3. **Fn 按下时要不要有任何指示灯反馈？**（如果不要蓝灯，要不要别的？还是完全不管？）
4. **RGB_LED_COUNT** 改了之后不会影响 Codex 的 HID 工作（config.h 共用但咱只改 RGB 宏）

---

## 5. 涉及文件

| 文件 | 改动内容 | 风险 |
|------|----------|------|
| `main/config.h` | RGB_LED_COUNT 修正 | 低 |
| `components/rgb/rgb_device.c` | 上电测试颜色/亮度 | 低 |
| `main/app/hid_app.c` | 去掉 set_fn_layer_rgb | 中（影响 Fn 交互行为） |
| `main/app/fn_actions.c` | 加减号亮度绑定 + 调色板确认 | 低 |
