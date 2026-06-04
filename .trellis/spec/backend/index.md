# Backend Development Guidelines

> Best practices for backend development in this project.

---

## Overview

SmartKB 固件工程的开发规范（ESP-IDF v5.5 + FreeRTOS + C）。此处 "backend" 对应设备层/嵌入式 C 代码，与前端（如果有屏端 UI）对称。

---

## Guidelines Index

| Guide | Description | Status |
|-------|-------------|--------|
| [Directory Structure](./directory-structure.md) | Device/app 分层目录布局 + 命名规范 | Done |
| [Database Guidelines](./database-guidelines.md) | ORM patterns, queries, migrations | N/A (embedded) |
| [Error Handling](./error-handling.md) | Error types, handling strategies | To fill |
| [Quality Guidelines](./quality-guidelines.md) | 代码质量标准、禁止项、必循模式、调度器框架规范、CR checklist | Done |
| [Logging Guidelines](./logging-guidelines.md) | Structured logging, log levels | To fill |

---

## How to Fill These Guidelines

For each guideline file:

1. Document your project's **actual conventions** (not ideals)
2. Include **code examples** from your codebase
3. List **forbidden patterns** and why
4. Add **common mistakes** your team has made

The goal is to help AI assistants and new team members understand how YOUR project works.

---

**Language**: All documentation should be written in **English**.
