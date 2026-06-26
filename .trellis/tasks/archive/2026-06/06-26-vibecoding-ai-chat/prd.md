# Vibe Coding Assist

## Goal

Complete a practical VibeCoding assist workflow focused on stable keyboard shortcuts for AI coding workflows. AI chat interface and automatic agent status/OLED notification bridge are intentionally dropped from this competition-stage task.

## What I already know

* The user originally wanted to complete two remaining items: vibe-coding assist and AI chat interface.
* The user has now decided not to build AI chat; this task should focus only on VibeCoding assist.
* The user considered Claude Code / Codex status reminders on OLED, but decided to pass on that plan for now because it may depend on personal tool configuration.
* For the competition-stage MVP, VibeCoding assist should focus only on stable shortcuts.
* The user wants three custom prompt shortcuts, not four.
* The user wants long Chinese prompt text support. Example required prompt:
  "先确认当前仓库身份：读取 AGENTS.md、.trellis/tasks 当前任务、.trellis/workspace 最新 journal。
  如果当前仓库里确实存在相关 spec、workflow 或交接文档，再补读它们。
  最后只采用那些能被当前仓库文件印证的背景信息。"
* The user does not want automatic Enter after inserting a prompt.
* The user decided not to implement the selected-file terminal shortcut for now.
* The repository already has prior AI cloud work, including firmware CDC protocol, AI client plumbing, PC App code, and related firmware specs.
* Current active task: `.trellis/tasks/06-26-vibecoding-ai-chat`.
* The archived AI cloud PRD explicitly lists three OLED/future feature areas: AI chat, AI translation, and VibeCoding assist; AI translation has already been implemented first, while AI chat and VibeCoding were left as later work.
* Existing architecture decision from the archived AI cloud PRD: PC App is the UI/control panel and clipboard bridge; ESP32 is the AI "brain" that calls the cloud model over WiFi.
* Existing PC App stack: FastAPI + local static HTML on `127.0.0.1:8520`, pystray tray app, pyserial CDC bridge, vanilla JS frontend.
* Existing firmware AI path: `qhAiTranslate` -> `task_ai()` -> `ai_translate()` -> CDC `AI:<text>` plus HID/OLED output.
* Existing shortcut path: Fn+C requests clipboard translation over CDC `CLIP`; Fn+T enters local keyboard translation mode.
* Current CDC protocol is line-based `CMD[:payload]\n` with a 512-byte line buffer on both firmware and PC App sides.
* Current PC App only logs `AI:<text>` responses; it does not render AI results in the web UI yet.
* Existing Fn action table already has two reserved macro actions on Fn+9 and Fn+10.
* Existing firmware-side `hid_type_string()` in `main/app/ai_app.c` maps ASCII only and skips non-ASCII characters, so firmware-only HID typing is not suitable for long Chinese prompts.
* Existing PC App already depends on `pyperclip`, so PC-side clipboard insertion is a feasible path for long/custom Chinese prompts.

## Assumptions (temporary)

* These features should reuse the existing CDC/PC App/AI client foundation rather than introducing a separate communication path.
* VibeCoding assist should act as local keyboard shortcut support, not as a general chat/code generation surface.
* Prompt shortcuts should be implemented as PC App-managed templates plus keyboard-triggered paste, so Chinese and longer prompts are supported.
* Firmware shortcut actions should use the existing Fn/action path and CDC/HID where appropriate.

## Open Questions

* None. Scope is clear enough for implementation.

## Requirements (evolving)

* Reuse existing SmartKB AI cloud architecture where possible.
* Preserve current firmware and PC App behavior unless explicitly changed.
* Add three configurable VibeCoding prompt slots.
* Store/edit prompt slots in PC App.
* Trigger prompt insertion from keyboard shortcuts without auto-submitting Enter.
* Add VibeCoding shortcut actions to the existing Fn action path.
* Preserve existing keyboard/OLED behavior.
* Keep existing firmware translation behavior unchanged.
* Keep the firmware device/app boundary intact if firmware changes are needed.

## Acceptance Criteria (evolving)

* [x] VibeCoding assist has three configurable prompt shortcuts.
* [x] Prompt shortcuts support long Chinese text at least as long as the user's repository-identity prompt.
* [x] Prompt insertion does not automatically press Enter.
* [x] User can edit prompt text in PC App.
* [x] Prompt shortcuts still work after PC App restart.
* [x] Shortcut actions work through the existing Fn/action path.
* [x] Existing CDC commands and WiFi/AI configuration flows continue to work.
* [x] Existing Fn+C / Fn+T translation behavior continues to work.

## Definition of Done (team quality bar)

* Tests or manual verification steps are added/updated where appropriate.
* Lint / typecheck / build checks pass for touched areas.
* Docs/spec notes are updated if behavior changes.
* Rollout/rollback is considered if risky.

## Out of Scope (explicit)

* Hardware redesign.
* Replacing the existing CDC protocol foundation unless repo inspection proves it is unsuitable.
* Full IDE plugin integration until MVP scope is confirmed.
* Cloud account management beyond the existing API key / endpoint settings unless explicitly included.
* AI chat interface.
* Multi-turn chat history.
* Agent status/OLED notification bridge.
* Claude Code / Codex hook integration.
* Any feature that depends on a user's personal AI tool configuration.
* Selected-file terminal shortcut.

## Technical Notes

* Initial task created for requirements discovery before implementation.
* Existing relevant files:
* `pc_app/main.py`
* `pc_app/static/index.html`
* `main/app/cdc_app.c`
  * `main/app/fn_actions.c`
  * `main/app/ai_app.c`
  * `main/app/ai_app.c`
  * `components/ai_client/ai_client.c`
  * `main/app/fn_actions.c`
  * `.trellis/spec/firmware/cdc-conventions.md`
  * `.trellis/spec/firmware/keyboard-conventions.md`
  * `.trellis/tasks/archive/2026-06/06-25-ai-cloud-development/prd.md`

## Expansion Sweep

### Future evolution

* VibeCoding assist could later grow into deeper Claude/Codex hooks, tray notifications, prompt templates, or IDE/developer-tool integration after the competition.

### Related scenarios

* Shortcuts should not interfere with existing Fn+C translation, Fn+T translation mode, or RGB shortcuts.
* Prompt shortcuts should avoid destructive clipboard behavior where possible, or restore the previous clipboard after paste if practical.

### Failure and edge cases

* New shortcuts must avoid emitting unintended host keys.
* HID shortcut sequences should release keys cleanly to avoid stuck modifiers.
* PC App must be running for long Chinese prompt paste; if it is not running, the keyboard should fail gracefully.
* Selected-file terminal behavior is deferred because it is platform/app dependent and less useful for the competition MVP.

## Requirements

* Provide exactly three VibeCoding prompt slots.
* Prompt text is editable from the PC App web UI.
* Prompt text is persisted by PC App so it survives PC App restart.
* Prompt shortcuts support long Chinese text, including the repository-identity prompt supplied by the user.
* Keyboard shortcuts trigger prompt insertion through the existing Fn/action path.
* Key bindings: Fn+9 = prompt slot 1, Fn+0 = prompt slot 2, Fn+F10 = prompt slot 3.
* Prompt insertion must not automatically press Enter.
* Existing Fn+C/Fn+T translation behavior and RGB shortcuts must continue to work.

## Acceptance Criteria

* [x] PC App shows three editable VibeCoding prompt fields.
* [x] Saving prompts persists them locally.
* [x] Fn+9, Fn+0, and Fn+F10 can request prompt slot 1, 2, and 3 from PC App.
* [x] PC App inserts the requested prompt into the active text field using clipboard paste.
* [x] Prompt insertion does not press Enter.
* [x] Firmware build passes.
* [x] PC App starts without syntax/runtime errors.

## Technical Approach

Use PC App as the long-text owner because firmware HID text typing currently supports ASCII only. Firmware Fn actions send short CDC commands such as `PROMPT:1`, `PROMPT:2`, and `PROMPT:3` to the PC App. The PC App stores prompt slots in a JSON config file, handles `PROMPT:n` messages from ESP32, temporarily places the prompt in the clipboard, and simulates paste into the active window. The final key bindings are Fn+9, Fn+0, and Fn+F10.

## Decision (ADR-lite)

Context: Custom Chinese prompts are too long and non-ASCII for the current firmware-only HID typing path.

Decision: Store and paste VibeCoding prompts from PC App, with firmware only acting as the shortcut trigger.

Consequences: PC App must be running for prompt shortcuts. In exchange, prompt length and Chinese text support are practical for the competition MVP, and the feature does not depend on Claude/Codex configuration.
