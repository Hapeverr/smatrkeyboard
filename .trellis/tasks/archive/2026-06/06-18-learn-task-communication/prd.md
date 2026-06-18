# 学习任务间通信方式与规范

## Goal

深入理解 SmartKB 项目中 FreeRTOS 任务间的通信机制、队列设计约定、以及 scheduler 框架的调度规范，为后续业务代码开发打下基础。

## What I already know

- 项目使用 FreeRTOS，scheduler 框架管理 7+ 个 task
- device/app 双层架构：device 层负责硬件操作，app 层跑 FreeRTOS task
- 有 scheduler、keyboard、hid、display、pose、buzzer、wifi、rgb 等模块
- 之前学过 scheduler 的 vSchedInit/vSchedStart、队列映射表、task_table 配置
- 用户希望系统学习通信方式以便后续开发业务代码

## Assumptions (temporary)

- 任务间通信主要靠 FreeRTOS Queue
- 可能存在其他通信方式（全局状态、事件组、直接函数调用等）

## Open Questions

- 当前各模块之间的具体通信链路是什么？
- 有没有统一的通信约定或模式？

## Requirements (evolving)

- 梳理所有任务间的通信方式
- 总结通信规范和约定
- 输出学习笔记

## Out of Scope (explicit)

- 不修改任何代码
- 不新增功能

## Technical Notes

- 待探索代码后补充
