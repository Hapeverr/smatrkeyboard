# Codex 项目交接审查与优化

## Goal

完成一次面向 Codex 后续接手开发的项目交接：系统审查现有 SmartKB 固件代码框架，总结当前架构、已完成能力、未完成链路和主要风险；客观评价前序 AI 开发产物的优缺点；在此基础上确定首批优化范围，并为后续实现任务建立清晰上下文。

## What I Already Know

* 用户第一次使用 Codex 管理本项目，希望先做交接任务，再进入优化。
* 用户说明此前项目主要由 deepseek 接入 Claude Code 完成；这个来源信息来自当前会话，不是仓库文件记录。
* 当前仓库由 Trellis 管理，`AGENTS.md` 指向 `.trellis/workflow.md`、`.trellis/spec/`、`.trellis/tasks/`、`.trellis/workspace/`。
* 当前无 active task；本任务已创建为 `.trellis/tasks/06-15-codex-handoff-review/`。
* 最新 journal 记录到 2026-06-15，显示已完成固件骨架、device/app 分层、scheduler 学习、键盘矩阵扫描 device 层、HID Boot Protocol 驱动和 TinyUSB HID spec 固化。
* 代码结构是单 ESP-IDF 工程：根 `CMakeLists.txt` 设置 `EXTRA_COMPONENT_DIRS=components`，`main/` 注册 app/task_table/main，`components/*` 注册各 device 组件。
* 当前核心分层意图清晰：
  * `components/*`：device 层，负责硬件/USB/NVS/WiFi 等底层操作。
  * `main/app/*`：FreeRTOS task 层，负责循环、队列收发、业务编排。
  * `main/task_table.c`：声明式任务表和队列表。
  * `components/scheduler/`：根据任务表/队列表创建 FreeRTOS queue 和 task。
* HID device 层和 USB 描述符实现较完整，已有 firmware spec：`.trellis/spec/firmware/tinyusb-hid-conventions.md`。
* 多个 app task 目前仍是 TODO stub，尚未真正串联 keyboard scan -> queue -> HID report/display/stats。
* 当前 dirty 状态包含 `.clangd`、`.claude/settings.local.json`、`managed_components/` 和本任务目录；前三项不是本任务创建的交接 PRD 内容，需要后续单独分类。

## Assumptions

* 这次任务的第一产物应是交接审查报告和优化路线，而不是立即重构大量代码。
* 优化应先处理真实风险和主链路断点，再处理命名/注释/风格等次要问题。
* 用户希望评价前序 AI 代码质量，但评价要基于代码事实，不做泛泛的模型评价。

## Open Questions

* 无。

## Requirements

* 审查当前代码框架，输出可供后续 Codex 开发使用的结构总结。
* 评价已有代码的优点、问题和风险，评价必须落到具体文件/模块/行为。
* 区分已完成能力、TODO stub、架构风险、工程配置风险。
* 给出优化优先级，说明每项优化的收益、风险和建议顺序。
* 在进入代码优化前，与用户确认本任务的 MVP 范围。
* 本任务第一阶段范围采用“交接审查 + 少量高优先级优化”：先产出审查总结，再落地 1-2 个明确、高收益、范围可控的优化。
* 首批优化选择 Candidate B：scheduler / queue 健壮性优化。

## Acceptance Criteria

* [x] 形成一份仓库内持久化的交接审查报告或 PRD 结论，覆盖架构、模块状态、优缺点、风险和优化路线。
* [x] 至少审查 `main/`、`components/scheduler/`、`components/keyboard/`、`components/hid/`、各 `main/app/*` stub 和 CMake/依赖配置。
* [x] 明确标注哪些结论来自仓库文件，哪些来自用户当前会话背景。
* [x] 给出首批优化方案，并由用户确认是否实施。
* [x] 首批优化限制在 1-2 个明确问题，避免交接任务演变为大规模重构。
* [x] `vSchedInit()` 对队列配置与 queueSlots 映射做防错检查，新增/遗漏队列映射时能尽早暴露。
* [x] `vSchedStart()` 对任务创建失败做显式检查或 fail-fast 处理。
* [x] 优化不改变现有 task/queue 表的公开结构，避免扩大影响面。
* [x] 如果实施代码优化，按 Trellis 流程读取相关 spec，运行可用的 build/lint/check。

## Definition of Done

* 交接材料已写入任务目录或合适文档位置。
* 用户确认首批优化范围。
* 若有代码改动：`idf.py build` 或可用替代检查通过；无法运行时明确说明原因。
* 若发现应固化的新约定，评估是否更新 `.trellis/spec/`。

## Out of Scope

* 未经确认前，不直接大规模重构现有框架。
* 不把 `managed_components/` 作为本任务的主要审查对象，除非涉及 TinyUSB 依赖策略。
* 不评价 deepseek/Claude Code 本身，只评价本仓库中可见的代码产物。
* 不处理硬件引脚最终确认、真实 USB 插板验证、WiFi/MQTT 业务细节，除非用户把它们纳入首批优化。

## Technical Notes

* 已读：`AGENTS.md`、`.trellis/workflow.md`、`.trellis/workspace/hapever/journal-1.md`。
* 已读：`.trellis/spec/firmware/index.md`、`.trellis/spec/firmware/tinyusb-hid-conventions.md`。
* 已读关键代码：`CMakeLists.txt`、`main/CMakeLists.txt`、`main/main.c`、`main/task_table.c`、`main/config.h`、`components/scheduler/*`、`components/keyboard/*`、`components/hid/*`、`main/app/*_app.c`。
* 初步优点：
  * 分层方向正确，device/app/scheduler/table 边界清楚。
  * HID 描述符代码和注释对学习友好，并已沉淀到 firmware spec。
  * `config.h` 集中硬件配置，降低散落硬编码风险。
* 初步风险：
  * app 层主链路大多仍是 TODO，键盘扫描和 HID 发送尚未连起来。
  * `keyboard_scan()` 内部事件缓存上限为 16，极端同时变化会截断事件；需要明确这是 MVP 取舍还是待优化问题。
  * `scheduler.c` 对 queueSlots 与 `emSchedQueueIdTdf` 的同步依赖较强，新增队列时容易漏改映射。
  * 目前存在用户/历史 dirty 文件，需要后续避免误纳入提交。
* 交接审查报告已写入：`handoff-review.md`。
* 验证结果：
  * `git diff --check` 通过。
  * 初始 `idf.py build` 未能运行：当前 shell 中 ESP-IDF Python env 路径与安装路径不一致，且 PowerShell 执行策略阻止直接加载 `export.ps1`。
  * 已找到 Codex shell 可用构建方式：设置 `IDF_TOOLS_PATH=C:\Espressif`、`IDF_PYTHON_ENV_PATH=C:\Espressif\tools\python\v5.5.4\venv`、`IDF_PYTHON_CHECK_CONSTRAINTS=0`，通过 `activate.py --export` 生成临时环境脚本，再用 `powershell -ExecutionPolicy Bypass` 加载后执行 `idf.py build`。
  * `idf.py build` 已通过，生成 `build/smartkb.bin`。

## Optimization Candidates

### Candidate A: 最小键盘 -> HID 主链路

* 内容：实现 `task_keyboard()` 调用 `keyboard_scan()` / `keyboard_get_events()`，把事件发送到 `qhKeyboardHid`；实现 `task_hid()` 从队列取事件并调用 `hid_keyboard_report()`。
* 收益：项目从“各 device 能初始化”推进到“键盘事件能进入 USB HID 输出链路”，最贴近产品主价值。
* 风险：需要定义矩阵位置到 USB HID Usage ID 的临时映射；当前硬件引脚仍是 TODO，真实板测可能受限。

### Candidate B: scheduler / queue 健壮性优化

* 内容：加强 `vSchedInit()` 对 queue 配置、queueSlots 映射、任务创建失败的校验；避免新增队列时漏改映射导致空指针或静默错误。
* 收益：小范围、低耦合、能提高后续所有 app 串联工作的安全性。
* 风险：不直接产生可见功能进展。
* 状态：已选为本任务首批优化。

### Candidate C: 工程卫生与交接文档固化

* 内容：整理 dirty 文件归属、检查 `.clangd` / `.claude/settings.local.json` / `managed_components/` 是否应纳入或忽略；把交接审查报告固化为文档。
* 收益：减少首次 Codex 接手时的工作树噪音和提交风险。
* 风险：偏流程治理，不解决固件主链路。

## Decision Log

* 2026-06-15: 用户选择方案 2，本任务范围为“交接审查 + 少量高优先级优化”。
* 2026-06-15: 用户选择 Candidate B 作为首批优化：scheduler / queue 健壮性优化。

## Technical Approach

* 在 `components/scheduler/scheduler.c` 内做局部增强，不重构 task table / queue table 数据结构。
* 队列初始化阶段：
  * 检查 `pstQueues == NULL` 与 `ucQueueCount > 0` 的矛盾输入。
  * 检查 `ucQueueCount <= SchedQueueMax`。
  * 检查每个 queue id 有对应 `queueSlots[i]`。
  * 检查 `ulItemSize`、`ulMaxItems` 为非零。
* 任务启动阶段：
  * 检查 task 函数指针和任务名。
  * 检查 `xTaskCreate()` 返回值，失败时记录错误并 fail-fast。
* 保留现有教学友好的注释风格，但避免为简单语句新增过度注释。

## Final Confirmation Draft

**Goal**: 完成 Codex 接手交接审查，并先落地 scheduler / queue 健壮性这一项低风险高收益优化。

**Requirements**:

* 输出并维护交接 PRD，记录代码框架、已知风险和优化路线。
* 首批代码优化只改 scheduler 健壮性，不打通键盘到 HID 主链路。
* 不处理 dirty 文件归属，不整理 `managed_components/` 策略，除非检查阶段发现它阻塞构建。

**Implementation Plan**:

* PR1: 读取相关 spec，修改 `components/scheduler/scheduler.c` 的输入校验和 fail-fast。
* PR2: 运行可用构建检查，补充交接审查结论。

## Complexity

Complex. 该任务包含交接审查、质量评价、优化路线选择和可能的后续代码改动，必须先收敛范围。
