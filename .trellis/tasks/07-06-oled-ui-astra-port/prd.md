# OLED UI menu animation port from oled-ui-astra

## Goal

将 `oled-ui-astra` 框架的菜单动画系统移植到 SmartKB 的 SSD1309 I2C 竖屏 OLED 上，替换当前静态 200ms 轮询刷新为带过渡动画的菜单 UI。

## What I already know

### 参考源码
- 上游：`AstraThreshold/oled-ui-astra`（实际仓库在 `dcfsswindy/oled-ui-astra`）— STM32 C++ OLED UI 框架，有平滑动画 + 易扩展架构
- ESP-IDF 移植版：`Pagrent/oled-ui-astra-idfcomponent` — 将核心 UI 框架移植为 ESP-IDF 组件，ESP32-S3 测试通过
- 参考框架用自己的 HAL 层（`ESP32S3_HAL.cpp`），绑定按键引脚和 OLED 引脚

### SmartKB 现有 OLED 环境
| 项目 | 现状 |
|------|------|
| 芯片 | SSD1309 |
| 接口 | I2C (0x3C)，共享 I2C0 总线 |
| 物理方向 | 竖屏（硬件 128×64 横屏 → 逻辑 64×128 竖屏） |
| 驱动层 | `esp_lcd_panel` + `waveshare/esp_oled_ssd1309` |
| 字体 | 16×24 源字体 → 缩放旋转到 8×12 |
| 字符/行 | 8 字符/行，约 10 行有效 |
| 帧率 | 当前 200ms（5fps）轮询刷新 |
| 绘制 API | `display_print_line()` / `display_printf()` 单行文本 |
| 输入 | 键盘矩阵 → FreeRTOS 队列 → display_app |
| 语言 | C（非 C++） |

### 当前 display_app 状态
- 5 行静态信息：翻译状态、SmartKB 标题、WiFi、按键名、WPM/计数
- `task_display()` 200ms 循环 drain 多个队列然后逐行 `display_write_line()`
- 没有菜单概念，纯信息展示

## Assumptions (temporary)

* 参考框架的"动画"核心是帧间插值（lerp），在 OLED 上逐帧重绘 UI 元素位置/透明度
* 参考框架的"菜单"是状态机驱动的多级页面结构
* 用户想保留竖屏方向，但加菜单导航（上下选择、进入/退出子菜单）
* 移植时不需要完整复刻所有 widget，只需要核心动画引擎 + 菜单框架

## Decisions (resolved 2026-07-06)

### 移植策略：路线「混合」—— u8g2 当画笔，现有驱动刷屏
- 引入 u8g2 仅作图形绘制层，配置为 **I2C + 竖屏 R1**，画到其 full framebuffer
- **不让 u8g2 直接碰 I2C**；每帧结束把 u8g2 buffer 通过现有
  `esp_lcd_panel_draw_bitmap()` 推给 SSD1309
- astra 的 menu / selector / camera / item 动画逻辑几乎零改动
- I2C 仍走共享 I2C0 总线，不新增第二套传输，不与 esp_lcd_panel 冲突

### 参考源码 HAL 实测（Pagrent/oled-ui-astra-idfcomponent）
- 原 HAL 用 **SPI + SH1106 + U8G2_R0 横屏 + 4 独立 GPIO 按键**
- 均需替换为 SmartKB 的 **I2C / SSD1309 / 竖屏 R1 / 矩阵键盘队列**

### 总览页（默认页）常驻信息
- 时间（WiFi NTP 授时；无网时显示「等待连接 WiFi」占位）
- WiFi 状态、WPM 打字速度
- AI 运行状态：复用 `translate_is_active()`，不扩展 ai_app（AI 忙/闲指示灯）

### 导航键位
- 进 / 出菜单：`Fn + M`（同键一键进出）
- 上 / 下移动：`Fn + ↑ / ↓`
- 确定 / 进入：`Fn + Enter`

### 第一版菜单项（MVP，3 项）
1. **RGB 灯**：颜色 / 亮度 / 效果（挂现有 rgb 驱动回调）
2. **姿态检测（pose）**：可调角度阈值 + 开关。开关走现成
   `pose_app_set_warning_enabled()`；阈值需给 pose_app 新增 RAM 变量
   替换写死的 `POSE_WARNING_DEG` 宏比较
3. **系统信息**：版本 / IP / 运行时长（只读）

### 帧率
- 当前 I2C 100kHz（~11fps 上限）；动画偏慢时评估提到 400kHz
  （需确认共享总线上 MPU6050 等设备兼容）

## Requirements

* 竖屏 64×128 OLED 上实现「总览页 → 图标菜单 → 子配置页」三层 UI
* 默认显示总览页（时间 / WiFi / WPM / AI 状态），布局适配竖屏
* `Fn+M` 进 / 出菜单，`Fn+方向` 移动，`Fn+Enter` 确定，切换有过渡动画
* 菜单含 RGB / Pose / 系统信息三项，子页可配置并回调现有驱动
* 引入 u8g2 作绘图层，经现有 esp_lcd_panel 刷屏，不破坏共享 I2C0 总线
* 时间经 WiFi NTP 授时，无网显示占位
* 不阻塞键盘扫描和 HID 报告

## Acceptance Criteria

* [ ] `idf.py build` 零错误通过
* [ ] 总览页竖屏显示时间 / WiFi / WPM / AI 状态，无网时间显示占位
* [ ] `Fn+M` 进 / 出菜单；`Fn+↑/↓` 移动；`Fn+Enter` 确定
* [ ] 菜单选中框 / 切换有可见过渡动画
* [ ] RGB 子页可改颜色 / 亮度 / 效果并生效
* [ ] Pose 子页可调参数并能开关姿态检测
* [ ] 系统信息页正确显示版本 / IP / 运行时长
* [ ] 不阻塞键盘扫描和 HID 报告，I2C 共享总线不冲突

## Definition of Done

* 代码通过 `git diff --check` 和 `idf.py build`
* 符合 `.trellis/spec/firmware/` 下所有相关规范
* 新增模块有清晰的 API 头文件

## Out of Scope (explicit)

* 完整复刻 astra UI 所有 widget
* 触摸/旋钮输入支持
* 中文/多语言字体

## Technical Notes

- 参考源码无法从 GitHub 直接拉取（网络不通）
- 当前 I2C 速度 100kHz，全屏刷新约需 `128*64/8 = 1024` 字节传输，每字节 9 个 I2C clock → ~90ms/帧，约 11fps 上限
- 参考框架是 C++，SmartKB 是 C — 移植需要 C 化或用 `extern "C"` 包裹
- `display_device.c` 只有字符级 API，动画需要像素级 framebuffer 操作
- 需要评估是否引入 `oled-ui-astra` 作为 git submodule 还是提取核心逻辑重写
