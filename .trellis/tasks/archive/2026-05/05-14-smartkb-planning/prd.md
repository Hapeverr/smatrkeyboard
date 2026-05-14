# 智键AIoT智能键盘 - 项目细分规划

## Goal

基于 ESP32-S3 开发 AIoT 智能机械键盘（SmartKB），参加全国大学生嵌入式芯片与系统设计竞赛（乐鑫赛道·选题五），7月底前完成 P0+P1+P2 全部功能。

## 决策记录

| 决策项 | 结论 | 原因 |
|--------|------|------|
| ESP-IDF 版本 | **v5.5.2** | 官方 PDF 明确指定 |
| IDE | **VS Code + ESP-IDF 插件** | 主流，资料丰富 |
| 矩阵规模 | **MVP 4×4，软件 N×M 可配** | 先跑通再扩展 |
| 键值映射 | **默认映射，后续可改** | 键帽可换，灵活应变 |
| USB HID | **加入 P0/P1** | 选题五天然加分项 |
| 云端方案 | **待定，预留 MQTT 接口** | 后续决定 |
| 分工 | 用户=代码+云端，队友=硬件 | |

## Requirements

### P0（核心，必须一期完成）

* [P0] ESP-IDF v5.5.2 工程搭建 + FreeRTOS 任务框架
* [P0] 4x4 GPIO 矩阵键盘扫描（状态机消抖，N×M 可配）
* [P0] 按键统计 + 滑动窗口 WPM 计算 + NVS 持久化
* [P0] OLED 本地数据显示（SSD1306 I2C），4 页切换
* [P0] USB HID 键盘模拟（ESP32-S3 Native USB）

### P1（重要，一期完成）

* [P1] MPU6050 姿态检测（互补滤波 + 动态基线校准）
* [P1] 蜂鸣器姿势报警（LEDC PWM 多音调）
* [P1] WiFi + MQTT 数据上云（节流发布 + 自动重连）

### P2（二期，6-7月完成）

* [P2] 云端 Web Dashboard（实时 WPM + 历史趋势 + 姿势统计）
* [P2] 久坐提醒超时报警
* [P2] 打字热力图显示（OLED + 云端）

### P3（可选，7月有余力）

* [P3] AI 姿态分类（TinyMaix / ESP-DL）

## Acceptance Criteria

* [ ] 4x4 矩阵键盘能准确识别每个按键，无鬼影
* [ ] USB HID 连接电脑后能正常输入字符
* [ ] WPM 滑动窗口能实时反映打字速度变化
* [ ] OLED 四页切换正常，数据显示准确
* [ ] MPU6050 能检测手腕姿态偏差并触发报警
* [ ] 蜂鸣器不同报警模式音调区分明显
* [ ] WiFi 断连能自动重连，MQTT 数据能到达云端
* [ ] Web Dashboard 能实时显示 WPM 和历史趋势
* [ ] 系统上电后所有任务稳定运行，不卡死不泄漏

## Definition of Done

* 所有 P0/P1 功能在实机上验证通过
* 代码符合 ESP-IDF v5.5 规范，模块职责清晰
* 参赛材料：技术报告 + 演示视频 + PPT + 开源代码

## Out of Scope

* 蓝牙 BLE（预留不实现）
* 弯曲传感器等额外硬件
* 移动端 APP（仅 Web Dashboard）
* AI 姿态分类（V2.0，P3）

## Technical Notes

* ESP32-S3-DevKitC-1，开发板从乐鑫官方淘宝店购买（赛后返 99 元代金券）
* ESP-IDF v5.5.2 + FreeRTOS + VS Code
* OLED (0x3C) 和 MPU6050 (0x68) 共享 I2C0，地址不冲突
* 使用 ESP-IDF v5.x 新 I2C API (`i2c_master_*`)
* ESP-IDF 内置 SSD1306 驱动 (`esp_lcd_panel_ssd1306`)
* NVS 分区存储统计数据，替代外置 Flash
* 矩阵设计：`config.h` 中 `ROW_NUM × COL_NUM` 可配，支持未来扩展
* 竞赛免费资源：边缘大模型网关 200w tokens + 百度文心一言 100w+ tokens
* 官方指定 ESP-IDF v5.5.2（PDF 第16页）
* 项目根目录：`D:\a_colleage\smatrkeyboard`

---

## 后续任务拆分（独立执行）

> 本轮仅完成**方案整理与确定**。以下每项都是独立任务，可逐个启动。

### Task 1：方案整理与确定 ✅ 本轮完成

- 产出：本 PRD + 决策记录 + 参考资料整理

### Task 2：开发环境搭建 + 工程骨架

- 安装 ESP-IDF v5.5.2 + VS Code
- 搭建 FreeRTOS 7 任务骨架
- `idf.py build` 零错误
- 硬件采购启动（队友并行）

### Task 3：矩阵键盘 + WPM 统计

- `keyboard.c/h` 状态机消抖，N×M 可配
- `stats.c/h` 滑动窗口 WPM + NVS 持久化

### Task 4：OLED 显示

- `display.c/h` SSD1306 驱动
- `ui_pages.c/h` 4 页管理

### Task 5：MPU6050 姿态检测

- `mpu6050.c/h` 驱动层
- `pose.c/h` 互补滤波 + 动态基线

### Task 6：蜂鸣器报警

- `alert.c/h` LEDC PWM 多音调

### Task 7：WiFi + MQTT 上云

- `cloud.c/h` WiFi 重连 + MQTT 节流发布

### Task 8：USB HID 键盘模拟

- TinyUSB 组件集成
- 按键事件双通道（HID + 统计队列）

### Task 9：Web Dashboard

- MQTT.js + ECharts 实时看板

### Task 10：整机联调 + 参赛材料

- 全模块联调 + 稳定性测试
- 技术报告 + 演示视频 + PPT

## 当前阻塞项

| 阻塞 | 影响 | 解法 |
|------|------|------|
| 硬件未采购 | 无法实机调试 | 队友尽快确认清单下单 |
| ESP-IDF 未安装 | 无法写代码 | Task 2 首要任务 |

## 参考资料

* 方案文档：`C:\Users\lenovo\Desktop\智键AIoT智能键盘项目方案.md`
* 官方赛题：`C:\Users\lenovo\Desktop\乐鑫.pdf`
* ESP-IDF 安装研究：`research/esp-idf-setup.md`
