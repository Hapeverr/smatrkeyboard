# 键盘 Fn 层动作扩展 — 简化 RGB 组合键绑定

## Goal

让开发者在键盘模块中**方便地**新增 Fn 组合键 → RGB 动作的绑定，而不是每次加一个动作都要改 4 个地方（枚举 + send_rgb_feedback + run_fn_action + s_fn_bindings）。

## What I already know

### 现有架构（hid_app.c）

- Fn 层检测：`fn_layer_active()` 遍历 `pressed_matrix[][]` 找到 `KC_FN`
- 绑定表：`s_fn_bindings[]` — 硬编码 9 个 `{row, col, key, action}` 条目
- 动作枚举：`smartkb_action_t` — 6 个值 (NONE / RGB_OFF / RGB_LAYER / RGB_BREATH / MACRO_1 / MACRO_2)
- 动作分发：`run_fn_action()` → `send_rgb_feedback()`，switch 硬编码
- Fn 状态机：`set_fn_layer_rgb()` — Fn 按下亮蓝灯，松开灭灯（除非已触发动作）

### 现有 RGB 通路（rgb_app.h / rgb_device.h）

- 所有 RGB 控制走 `ctx->qhRgbCommand` 队列
- `rgb_command_t` 支持 4 种 effect: OFF / SOLID / BLINK / BREATH
- 工厂函数：`rgb_make_off()` / `rgb_make_solid()` / `rgb_make_blink()` / `rgb_make_breath()`
- 颜色工厂：`rgb_make_color(r, g, b)`

### Spec 约束（keyboard-conventions.md + rgb-conventions.md）

- Fn 动作必须走 app 队列（`ctx->qhRgbCommand`），**禁止**直接调 `led_strip_*`
- Fn 行为归属 `hid_app.c`
- 宏动作扩展点已预留（MACRO_1 / MACRO_2 占位）
- Fn 绑定要么发 HID 键，要么执行本地动作，不能两者都做

### 痛点

当前加一个新 RGB 动作的步骤：
1. 在 `smartkb_action_t` 枚举加新值
2. 在 `send_rgb_feedback()` 的 switch 加新 case
3. 在 `run_fn_action()` 的 switch 加新 case（或者合并）
4. 在 `s_fn_bindings[]` 加新条目

→ 枚举和 switch 是耦合的，动作越多越臃肿。

## Assumptions (temporary)

- 用户需要的是**更灵活的 Fn 动作注册机制**，而非推翻现有 Fn 架构
- RGB 动作是最紧迫的用例（用户在 issue 中明确提到）
- 未来可能还要加非 RGB 的本地动作（如切换 WiFi、显示状态等）

## Open Questions

- 新增 RGB 动作的类型：是要切换颜色、调节亮度、还是切换效果模式？
- 是否需要**泛化**动作分发（用函数指针/回调表替代 switch），还是只需要**补几个 RGB 动作**就行？
- Fn 绑定表要不要抽出来（从 `hid_app.c` 移到独立文件如 `fn_bindings.h`），方便独立编辑？

## Requirements (evolving)

- 能用 Fn + 某键 触发任意已注册的 RGB 命令
- 添加新动作时改动点尽量少（理想情况：只改 1 个地方）

## Acceptance Criteria (evolving)

- [ ] `idf.py build` 零错误通过
- [ ] `git diff --check` 通过
- [ ] 无 `led_strip_*` 调用在 `components/rgb/` 以外出现
- [ ] Fn 动作走 `ctx->qhRgbCommand` 队列

## Definition of Done

- 代码通过 build + lint
- Spec 约定无违反

## Out of Scope (explicit)

- 多层 Fn（Fn1 / Fn2 / Fn3）
- 动态改键（运行时重映射）
- 宏录制/回放（MACRO_1/2 仅保留占位）

## Technical Notes

- `hid_app.c` 当前 ~310 行，离 400 行限制还有空间
- `s_fn_bindings[]` 9 条，`smartkb_action_t` 6 个值
- `send_rgb_feedback()` + `run_fn_action()` 两个 switch 可以合并
- Spec 允许的数据流：`hid_app` → `rgb_send_command()` → `ctx->qhRgbCommand` → `task_rgb`
