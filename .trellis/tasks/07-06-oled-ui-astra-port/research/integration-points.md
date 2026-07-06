# 接入点地图（现有代码侦察结论）

> 只读侦察，精确到 `file:line + 签名`。移植时按此接线，不必重新摸。
> 仓库根 = `D:\a_colleage\smatrkeyboard`。基线分支 `oledui`（动手前核实）。

## 1. display_app —— OLED 主循环
- 入口 `task_display(void *pvParameters)` — `main/app/display_app.c:69`，参数 `stSchedCtxTdf *ctx`
- 刷新周期 `DISPLAY_REFRESH_MS 200U`（`:10`），末尾 `vTaskDelay`（`:125`），5Hz 全量重绘
- drain 3 队列（非阻塞排空到最新）：
  - `ctx->qhWifiDisplay` → `drain_wifi_queue`（`:32`），`display_msg_t{char text[64]}`（`config.h:158`），来自 `task_wifi`
  - `ctx->qhKeyboardDisplay` → `drain_keyboard_queue`（`:43`），`keyboard_event_t{row,col,pressed}`
  - `ctx->qhPoseDisplay` → `drain_pose_queue`（`:58`），`pose_data_t{pitch,roll,yaw,tilt}`（`config.h:150`）
- WPM：不走队列，每帧 `stats_get_snapshot(&stats)`（`:94`），字段 `stats.wpm`（`stats_device.h:17`），`void stats_get_snapshot(stats_snapshot_t*)`（`stats_device.h:23`）
- WiFi：局部 `display_msg_t wifi_msg`（`:74`）+ `bool wifi_valid`，文本成品串
- 翻译/AI 忙：每帧 `translate_get_status(buf,size)`（`:104`），忙闲 `translate_is_active()`（`translate_app.c:36`，读 `s_state` TM_IDLE/TM_TRANSLATING）。**ai_app.c 未导出 running 标志**
- 唯一绘制路径 `display_write_line(line, fmt, ...)`（静态封装 `:17` → `display_print_line`）。行布局：0=翻译,5=CNT/POSE,6=WPM,7=Key,8=WiFi,9=SmartKB

## 2. RGB 驱动
- Device 头 `components/rgb/include/rgb_device.h`：`rgb_color_t{u8 r,g,b}`（`:16`）、`rgb_effect_t{OFF,SOLID,BLINK,BREATH}`（`:25`）、`rgb_command_t`（`:40`）
- **菜单子页应调高层封装（带 NVS 持久化）** `main/app/fn_actions.c`：
  - `fn_actions_rgb_set_color(ctx, r, g, b)`（`:161`）
  - `fn_actions_rgb_set_effect(ctx, rgb_effect_t)`（`:167`）
  - `fn_actions_rgb_set_brightness(ctx, level)`（`:178`，level 0~10）
  - 状态 `s_brightness_idx/s_color_idx/s_effect_idx`（`:30-32`），8 色板 `s_color_palette[8]`（`:40`），10 档亮度 `BRIGHTNESS_TABLE[10]`（`:35`），NVS 键 `"rgb_color"/"rgb_bright"/"rgb_effect"`

## 3. Pose 姿态检测
- Device `components/pose/pose_device.c`：`pose_init()`（`:225`）、`pose_read_all(pose_raw_data_t*)`（`:332`）。**device 层无启停/无阈值**
- App `main/app/pose_app.c`：
  - `pose_app_set_warning_enabled(bool)`（`:41`）← **菜单开关回调**
  - `pose_app_is_warning_enabled()`（`:47`）
  - 开关变量 `static volatile bool s_warning_enabled=true`（`:39`）
  - 异常判定 `pose_is_abnormal()`（`:64`），比较 `pose->tilt > POSE_WARNING_DEG`（`:70`）
- **阈值 `POSE_WARNING_DEG 15.0f` 是编译期宏**（`config.h:96`）。可调阈值需新增 RAM 变量替换 `:70` 的比较

## 4. 键盘 Fn 键 —— 识别与分发
- Fn 物理位 row5/col12 `{KC_FN,0}`（`keymap.h:211`），`KC_FN 0xF0`（`:29`）
- 键位：M=(4,7)、Enter=(3,12)、Up=(4,15)、Down=(5,15)、Left=(5,14)、Right=(5,16)
- Fn 识别 `fn_layer_active()`（`hid_app.c:47`）；替换键 `effective_key_for_position()`（`:64`）
- **Fn+X 注册表 `fn_bindings[]`**（`fn_actions.c:312-342`），条目 `{row,col,{HID_kc,mod},action_cb}`（`fn_actions.h:25`）
- 查找 `fn_find_binding(row,col)`（`fn_actions.c:350`），回调 `typedef void(*fn_action_cb_t)(stSchedCtxTdf*)`（`fn_actions.h:22`）
- **分发点** `hid_app.c:169-174`：按下 + Fn 激活 → `binding->action_cb(ctx)`（`:172`）
- 新增挂载：Fn+M(4,7 未占) / Fn+Enter(3,12) 加回调；Fn+方向 (5,14/15/16) 现被 HOME/PAGEDOWN/END 占（action_cb=NULL 纯 HID）
- **菜单是"模式"**：打开后 Fn+方向/Enter 需在 `hid_app.c` 分发层按"菜单是否打开"路由到导航，而非发 HID

## 5. WiFi 与授时
- `wifi_get_state()`（`components/wifi/include/wifi_device.h:66`），状态枚举 `wifi_device_status_t{IDLE,CONNECTING,RETRYING,ONLINE,FAILED}`（`:33`），在线判 `status==WIFI_DEVICE_ONLINE`，结构含 IP（`:46`）
- App `task_wifi()`（`wifi_app.c:29`）每 500ms 轮询，变化推 `qhWifiDisplay`
- **SNTP/NTP 不存在**：全量 grep sntp/esp_sntp/ntp/settimeofday 零命中。时钟需从零接 `esp_netif_sntp_init()`（在 ONLINE 后启动）

## 6. display_device 绘制层
- API：`display_init`（`display_device.h:12`）、`display_draw_char/text`、`display_print_line/printf`
- `esp_lcd_panel_draw_bitmap` 仅 2 处：清屏 `display_device.c:93`、绘字符 `:127`
- 面板 1bpp（`:76`），**逻辑 64×128 竖屏 / 硬件 128×64 横屏**（`:14-17`）
- 逻辑→硬件旋转（`:124-125`）：`hw_x=y; hw_y=HW_HEIGHT-x-CHAR_WIDTH` + `esp_lcd_panel_mirror(panel,false,true)`（`:86`）
- **无全屏 framebuffer**：直接逐字符 draw_bitmap，清屏用栈 `zero_row[128]`（`:91`）
- 面板句柄 `s_oled_panel` 是 static（`:27`）。**移植需在 display_device.c 内新增全屏 buffer + flush 接口**（u8g2 的 1KB buffer 正好充当此 framebuffer，flush 整屏一次 draw_bitmap）

## 7. config / 常量（`main/config.h`）
- I2C：`I2C0_CLK_SPEED 100000`（`:77`）、`SCL GPIO_NUM_9`（`:75`）、`SDA GPIO_NUM_8`（`:76`）、`PORT 0`（`:78`）、`TIMEOUT_MS 100`（`:79`）
- 地址：`OLED_I2C_ADDR 0x3C`（`:82`）、`MPU6050 0x68/0x69`（`:83-84`）
- 分辨率宏不在 config.h，全在 `display_device.c:14-23`
- 调度上下文 `stSchedCtxTdf`（`config.h:192-202`，9 个 QueueHandle_t）；队列 ID 枚举 `emSchedQueueIdTdf`（`:210`）

## 接入点速查（实施用）
- **渲染**：display_device.c 新增全屏 buffer + flush（u8g2 buffer 充当）
- **事件**：`fn_action_menu_*` 回调挂 `fn_bindings[]`（`fn_actions.c:312`），入口 `hid_app.c:172`，菜单模式在分发层拦截 Fn+方向/Enter
- **动作目标**：RGB→`fn_actions_rgb_set_color/effect/brightness`；Pose→`pose_app_set_warning_enabled` + 新增可写阈值；WiFi 只读 `wifi_get_state`
- **时钟**：自建 SNTP（项目当前无）
- **总览注入**：WPM=`stats_get_snapshot`；AI 忙=`translate_is_active`
