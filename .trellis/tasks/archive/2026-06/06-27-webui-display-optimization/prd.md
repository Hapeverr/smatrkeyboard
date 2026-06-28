# WebUI Display Interface Optimization

## Goal

优化 SmartKB PC App 的 Web 控制面板 (`pc_app/static/index.html`) 的显示界面。与 Codex 正在做的剪贴板翻译管线 (`06-27-clipboard-translation-debug`) 并行开发，互不干扰，最后合并。

## What I Already Know

* 当前 WebUI 是单文件 `pc_app/static/index.html`（763行），内联 CSS + JS。
* PC App (`pc_app/main.py`) 是 FastAPI + pystray 系统托盘应用，端口 8520。
* 现有 API：`/api/status`, `/api/prompts`, `/api/rgb`, `/api/rgb/effect`, `/api/rgb/brightness`, `/api/wifi`, `/api/config`, `/api/reboot`, `/api/quit`。
* 现有页面分区：总览(overview)、WiFi、AI 配置、VibeCoding 提示词、RGB 灯光、系统。
* Codex 的翻译 PRD 明确将 WebUI 工作排除在外（"Out of Scope: WebUI visual redesign or dashboard layout optimization"），并说明"WebUI display/interface optimization is intentionally separate"。
* 翻译管线完成后，OLED 会显示状态（AI:run / AI:ok / AI:err / CB:emp / PC:Off），但 WebUI 目前没有任何翻译状态展示。
* PC App 的 `main.py` 在收到 `AI:` 消息时只是 `print` 到日志，没有通过 API 暴露给 WebUI。
* 项目使用 Trellis 工作流，任务目录 `.trellis/tasks/06-27-webui-display-optimization/`。
* 需要新建分支，与 `fix-rgb-led`（Codex 的工作分支）隔离，最后合并。

## Assumptions (temporary)

* 优化范围限定在 `pc_app/static/index.html`（HTML/CSS/JS），如需要新 API 则在 `pc_app/main.py` 加。
* 不改动固件代码（`main/`、`components/`），除非需要 CDC 协议扩展。
* 翻译状态展示可能需要 PC App 新增 API 端点来转发 ESP32 上报的翻译状态。

## Open Questions

* "显示界面优化"具体指什么？是纯视觉美化、信息架构重组、还是新增翻译状态展示？
* 是否需要新增翻译状态相关的 API？
* 是否需要适配移动端/响应式？
* 分支名用什么？

## Requirements (evolving)

* WebUI 显示界面优化，与翻译管线并行开发，独立分支。

## Acceptance Criteria (evolving)

* [ ] WebUI 在浏览器中正常渲染，所有现有功能不变。
* [ ] 新分支可干净合并回 Codex 的工作分支。

## Definition of Done

* WebUI 变更通过人工验证（浏览器打开 `http://127.0.0.1:8520`）。
* 不引入 JS 错误。
* 现有 API 调用不受影响。

## Out of Scope (explicit)

* 固件代码修改（除非 WebUI 需要新 CDC 协议字段）。
* 翻译管线逻辑（Codex 负责）。
* PC App 打包/分发流程。

## Technical Notes

* 关键文件：
  * `pc_app/static/index.html` — WebUI 单文件（763行）
  * `pc_app/main.py` — FastAPI 后端 + 系统托盘（669行）
* 背景图：`webui-bg-16x9.png`、`webui-girl.png`
* 当前设计系统：CSS 变量驱动，毛玻璃面板风格，蓝紫渐变主色调
