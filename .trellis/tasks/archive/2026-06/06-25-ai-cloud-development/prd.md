# SmartKB 云端 AI 功能开发 — 阶段规划

## 总体方向

PC App（可视化面板）+ ESP32（AI 大脑），通过 USB CDC 串口通信。ESP32 通过 WiFi 自行调用云端大模型 API，PC App 只做 UI 和剪贴板中转。

## 核心架构

```
┌── PC App（遥控器）──────┐     CDC      ┌── ESP32（大脑）──────────┐
│  API Key 配置            │───"CFG:..."──▶  NVS 存储               │
│  RGB 灯光控制             │───"RGB:..."──▶  rgb_device 执行        │
│  剪贴板服务               │◀──"CLIP"────  读剪贴板 → WiFi 调 AI   │
│  翻译结果展示             │◀──"OK:..."───  HID 打字 + OLED 显示   │
└──────────────────────────┘              └─────────────────────────┘
```

- **ESP32 负责**：AI API 调用、HID 输出、OLED 显示、RGB/蜂鸣器/外设、WiFi 联网
- **PC App 负责**：配置面板、剪贴板中转、可视化反馈、指令转发
- **通信协议**：USB CDC 串口，`CMD[:payload]\n` 文本格式

---

## OLED 新增界面（3 个）

| 界面 | 进度 | 说明 |
|------|------|------|
| AI 聊天 | 📋 规划中 | 具体内容待定 |
| AI 翻译 | 🔜 优先开发 | 核心功能，见下方详述 |
| VibeCoding 辅助 | 🔮 后续 | 预留扩展 |

---

## AI 翻译 — 详细设计

### 入口方式

| 入口 | 触发 | 输入来源 | 说明 |
|------|------|----------|------|
| 键盘翻译 | Fn+T 进入翻译模式 | 按键 → ESP32 本地缓冲区 | Backspace 删字，Enter 提交，Esc 取消 |
| 剪贴板翻译 | Fn+C 一键直达 | ESP32 发 CLIP → PC App 回传 | 不经过翻译模式，直接翻译 |

### 统一出口

```
键盘输入 ──┐
           ├──▶ ai_translate(text) ──▶ 云端 API ──▶ HID 输出 + OLED 显示
剪贴板 ────┘
```

### OLED 显示流程

```
翻译模式 → 实时显示打字缓冲区（8 字竖屏）
剪贴板   → 直接显示 "请求中..."
完成     → "AI ok✓"（3 秒后恢复键盘状态）
```

---

## AI API 配置

- API Key / 端点等配置在 PC App UI 配置
- 配置通过 CDC 写入 ESP32 NVS 持久化存储
- ESP32 端抽象 `ai_client.h` 接口，换 API 只改一个文件
- 默认对接国内大模型

---

## 技术要点

- **USB 复合设备**：HID 键盘 + CDC 串口（一根 USB 线两用）
- **PC App**：系统托盘 + 本地 Web UI，检测 USB 插入自动启动、拔出自动退出
- **CDC 协议**：`CMD[:payload]\n` 文本格式，预留命令扩展，单行最大 512 字节
- **CDC 接收**：cdc_app task 阻塞轮询 `tud_cdc_read()`，10ms 间隔，`\n` 分行解析
- **命令路由**：集中路由到已有队列，不跨模块直调
- **API 调用**：ESP32 WiFi HTTP POST + JSON
- **单文件 ≤400 行**，device 层不调 FreeRTOS API
- **走队列通信**，禁止跨模块直调硬件

### CDC 协议命令表

| 方向 | 命令 | 触发 | 落地 |
|------|------|------|------|
| ESP32→PC | `CLIP` | Fn+C | — |
| PC→ESP32 | `OK:<text>` | CLIP 响应，≤512B | cdc_app → 翻译流水线 |
| PC→ESP32 | `EMPTY` | 剪贴板空 | cdc_app → OLED "空" |
| PC→ESP32 | `ERR:<reason>` | 出错 | cdc_app → OLED |
| PC→ESP32 | `RGB:255,128,0` | 色盘选取 | → `qhRgbCommand` |
| PC→ESP32 | `RGB:effect:solid\|breath\|blink\|off` | 效果切换 | → `qhRgbCommand` |
| PC→ESP32 | `RGB:bright:0~10` | 亮度滑块 | → `qhRgbCommand` |
| PC→ESP32 | `CFG:key:sk-xxx` | 配置页保存 | → `qhCfgCommand`（新队列） |
| PC→ESP32 | `CFG:endpoint:https://...` | 配置页保存 | → `qhCfgCommand` |
| ESP32→PC | `ERR:unknown:XXX` | 不认识命令 | — |

### 新增 Task

| Task | 队列 | 职责 |
|------|------|------|
| `cdc_app` | 无（直接收 CDC 流） | 收字节→分行→解析 CMD→路由到对应队列；超时 1s 处理 |
| `cfg_app` | `qhCfgCommand`（新） | 接收 CFG 命令，写入 NVS，响应确认

---

## 模块拆分

| 模块 | 内容 | 优先级 |
|------|------|--------|
| 1. USB CDC 复合设备 | TinyUSB HID + CDC 双设备 | P0 基础 |
| 2. PC App 框架 | 托盘 + Web UI + CDC 通信 | P0 基础 |

### 模块 2 技术栈

- **后端**：FastAPI + uvicorn（localhost:8520）
- **托盘**：pystray（右键菜单 → 打开设置/退出）
- **串口**：pyserial + `serial.tools.list_ports`（VID:PID=303A:4002 自动发现）
- **前端**：纯 HTML + Vanilla JS（FastAPI serve 静态文件）
- **打包**：PyInstaller --onefile → `SmartKB.exe`
- **插拔感知**：轮询 COM 口列表，1 秒间隔

### 模块 2 配置页 MVP

| 区域 | 控件 |
|------|------|
| 🔑 AI 配置 | API Key 输入框、端点 URL 输入框、保存按钮 |
| 💡 RGB 灯光 | 色盘 + 效果切换（常亮/呼吸/闪烁/关闭）+ 亮度滑块 0~10 |
| 📡 连接状态 | ESP32 连接指示灯 + WiFi 状态文本 |
| 3. CDC 协议层 | `CMD[:payload]\n` 解析 + 命令路由 | P0 基础 |
| 4. AI Client | `ai_client.h` 抽象接口 + HTTP 调用 + ai_app task | P1 核心 |

### 模块 4 技术方案

- **模型**：DeepSeek（OpenAI 兼容 API），换模型只改 URL + Key
- **HTTP 客户端**：`esp_http_client`（ESP-IDF 内置）+ mbedTLS HTTPS
- **Task**：`ai_app` 独立 FreeRTOS task，阻塞等待 HTTP 响应
- **队列**：`qhAiTranslate`，类型 `ai_request_t {text[512], caller}`
- **接口**：`ai_translate(text, from, to) → 结果写入翻译结果队列`

### 模块 4 错误处理

| 场景 | 策略 | OLED |
|------|------|------|
| WiFi 断连 | 不重试，直接返回 | "WiFi:断" |
| DNS/超时 | 重试 1 次 → 放弃 | "网络错" |
| 401 Key 无效 | 不重试 | "Key错" |
| 429 限频 | 等 3s 重试 1 次 | "请稍后" |
| 500 服务错 | 重试 1 次 | "服务错" |
| 5. 剪贴板翻译 | Fn+C → CLIP 命令 → PC 回传 → 翻译 | P1 核心 |
| 6. 键盘翻译 | Fn+T 翻译模式 → 本地捕获 → 翻译 | P1 核心 |

### 模块 5：剪贴板翻译（Fn+C）

```
Fn+C → CDC 发 CLIP → PC 回 OK:text → 语言检测 → ai_translate()
→ ai_app 收结果 → HID 模拟打字 + OLED "AI ok✓"（3s）
```

- **语言检测**：统计 ASCII/中文字符比例，自动选反方向翻译
- **PC 超时**：1s 无应答 OLED "PC:离线"

### 模块 6：键盘翻译（Fn+T）

- **进入**：Fn+T，Fn 回调表加 `ACTION_TRANSLATE_MODE`
- **捕获**：翻译模式下按键不进 HID，写入本地 256 字节缓冲区
- **操作**：普通键录入 / Backspace 删字 / Enter 提交 / Esc 取消
- **OLED**：实时显示缓冲区（8 字竖屏）
- **输出**：ai_app 统一发 HID 按键 + OLED 结果

### 翻译统一输出路径

```
ai_translate() 结果 → ai_app → qhHidEvent（模拟打字）+ qhDisplayCommand（OLED）
```
| 7. PC App 配置页 | API Key 设置 + RGB 控制面板 | P2 |
| 8. AI 聊天界面 | 需求细化后 | P3 |
| 9. VibeCoding 辅助 | 后续 | P4 |

---

## 协作分工

| 模块 | 负责人 |
|------|--------|
| ESP32 固件（全部） | hapever |
| PC App（桌面应用） | hapever |
| PC App UI 美化 | 队友（可选） |

---

## 验收标准

- `idf.py build` 零错误
- USB CDC 串口可收发
- PC App 插拔自动启停
- OLED 实时显示打字缓冲
- 翻译一句话并 HID 输出（可先 mock API）
- 剪贴板一键翻译可用
- API Key 通过 PC App 配置 → 写入 ESP32 NVS

---

## 决策记录

1. **CDC 而非 WiFi 做 PC-ESP32 通信** — 一根 USB 线两用，利用 PC 现有剪贴板能力
2. **ESP32 自己调 AI** — AIoT 标准：设备独立联网 + 边缘智能
3. **PC App = 纯可视化面板** — 不下发业务逻辑，只做配置和指令转发
4. **PC App 插上自启、拔掉自退** — 用户零感知
5. **剪贴板翻译独立快捷键** — Fn+C 一键直达，不经过翻译模式
6. **CDC 命令集中路由** — cdc_app 分行解析后走已有队列，不直调模块
7. **CFG 配置独立 task** — cfg_app + qhCfgCommand，NVS 持久化
8. **RGB 三通道调节** — 0~255 每通道 + 4 种效果（常亮/呼吸/闪烁/关闭）+ 10 档亮度
9. **命令超时 1 秒** — CLIP 无应答 OLED 显示"PC:离线"
10. **行缓冲 512 字节** — 单条命令最大长度
