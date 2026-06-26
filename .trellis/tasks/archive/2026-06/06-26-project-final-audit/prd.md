# Project Final Audit

## Goal

Review the SmartKB repository before declaring the project feature-complete. The user believes almost all intended functionality is implemented and wants a careful final audit for unreasonable design choices, missing project-end work, and items that should be handled before shifting into hardware/debug-only mode.

## What I already know

* The user wants an audit and planning conversation, not immediate implementation.
* Current Trellis context reports no active task before this audit task was created.
* Recent journal entries show completed work for AI cloud features, WiFi config auto reboot, and VibeCoding prompt shortcuts.
* The project is a SmartKB ESP-IDF / FreeRTOS firmware repository with PC app support.
* Existing specs cover firmware conventions for TinyUSB HID, CDC, keyboard, WiFi, RGB, buzzer, and I2C/display.

## Assumptions (temporary)

* The audit should prioritize project-readiness risks over new feature ideas.
* Hardware bring-up and tuning can remain out of scope unless the code clearly lacks the hooks needed for debugging.
* Findings should be actionable and ranked so the user can decide whether to close the project or schedule a small cleanup pass.

## Open Questions

* Resolved: the user asked to apply the cleanup fixes after the audit.

## Requirements (evolving)

* Inspect repository structure, firmware modules, PC app, specs, docs, and recent task artifacts.
* Identify missing or unreasonable areas with concrete file references when possible.
* Separate must-fix-before-finish issues from debug-phase follow-ups and optional polish.
* Avoid relying on memory or conversation-only context; use repository files as evidence.
* Perform a stricter final audit before project close: protocol consistency checks, PC App API-level smoke checks, firmware size/partition analysis, and deeper static risk scanning.

## Acceptance Criteria (evolving)

* [x] Audit covers firmware task wiring, config consistency, feature paths, PC app integration, docs/spec consistency, and build/test readiness.
* [x] Findings are grouped by severity or finish-blocking status.
* [x] Each important finding cites repository evidence.
* [x] A recommendation is given on whether the project can move to debug-only mode.

## Definition of Done (team quality bar)

* Repo inspection completed with notes recorded in this PRD.
* Any commands run and limitations are recorded.
* Production code changes are limited to the explicitly requested final-audit cleanup fixes.
* Next-step recommendation is clear.

## Out of Scope

* Hardware flashing, physical matrix validation, or live device debugging.
* Adding new product features.

## Decision (ADR-lite)

**Context**: The initial audit found the project broadly feature-complete with a few cleanup risks. The user chose a stricter final audit before ending feature development.

**Decision**: Continue auditing without production-code changes. Expand coverage to protocol consistency, PC App API smoke checks, binary size/partition risk, and deeper static checks.

**Consequences**: The output should be a more authoritative closeout recommendation. Any discovered fixes should be listed and ranked, not implemented unless the user asks for a follow-up task.

## Technical Notes

* Task directory: `.trellis/tasks/06-26-project-final-audit`
* Relevant specs to inspect: `.trellis/spec/firmware/index.md`, `.trellis/spec/backend/index.md`, `.trellis/spec/guides/index.md`.
* Relevant recent history: `.trellis/workspace/hapever/journal-1.md`.

## Audit Findings

## Cleanup Pass Implemented

The user approved fixing the small before-finish cleanup items. Implemented changes:

* `main/app/cdc_app.c`: `cdc_app_send_clip()` now starts the shared CLIP pending state before writing `CLIP\n`, so the CDC task's 1s timeout can publish `PC:Off`. Pending CLIP responses now `continue` after handling to avoid duplicate `OK:/EMPTY/ERR:` processing.
* `main/app/wifi_app.c`: WiFi status changes are sent over CDC as `STATE:<status>\n` using the same short status strings already used by OLED, for example `STATE:WiFi:OK`.
* `main/app/hid_app.c`: HID full-report debug logging defaults to disabled for final firmware.
* `pc_app/main.py`: prompt save now writes the new prompt config first and updates in-memory `g_prompts` only after persistence succeeds. Failed saves no longer leave RAM state inconsistent with disk.
* `.trellis/spec/firmware/cdc-conventions.md`: CDC command table now documents `STATE:<status>`, `REBOOT`, and `BYE`.

### Overall Recommendation

The project is close enough to feature-complete to move into hardware/debug mode. The core firmware architecture is wired: scheduler task table includes keyboard, display, pose, HID, buzzer, WiFi, stats, RGB, CDC, CFG, and AI tasks; queue slots match `config.h`, `task_table.c`, and `scheduler.c`; the build passes.

Before calling it fully finished, schedule one small cleanup pass for CDC/PC status correctness and debug noise. These are not large feature gaps, but they will make hardware debugging less confusing.

### Suggested Before-Finish Cleanup

1. `main/app/cdc_app.c` / `main/app/cdc_app.h`: `cdc_app_send_clip()` records the CLIP timestamp with `cdc_notify_clip_sent()`, but it cannot set `task_cdc()`'s local `clip_pending` flag. The spec and header say CLIP should start a 1s timeout and show `PC:Off`; current code has the timeout branch, but it is never activated by Fn+C.
2. `main/app/wifi_app.c` / `pc_app/main.py`: the PC App parses `STATE:` messages and exposes WiFi status in the web UI, but firmware currently only publishes WiFi status to the OLED queue and logs it. The PC App status field can stay stale even when OLED is correct.
3. `main/app/hid_app.c`: `DEBUG_REPORT` is hardcoded `true`, so every key event can print full HID reports. This is useful for Proteus/bring-up, but noisy for final firmware and can affect timing/log readability.
4. `build` output: `smartkb.bin` is `0xf6b00` bytes and the app partition has only `0x9500` bytes, 4%, free. Any extra feature or heavy logging can overflow the default app partition. Either freeze features now or plan partition-size/optimization work before more additions.
5. `.trellis/spec/firmware/cdc-conventions.md`: firmware implements PC->ESP32 `REBOOT` and replies `BYE`, but the CDC command table does not document `REBOOT` or `BYE`. This is a protocol-documentation gap, not a runtime blocker.
6. `pc_app/main.py`: `/api/prompts` updates in-memory `g_prompts` before `save_config()`. If `%APPDATA%\SmartKB` is not writable, the API returns `ok:false` but the in-memory prompt state has already changed. In a normal Windows user profile this should persist; in restricted environments it can confuse validation.

### Debug-Phase Follow-Ups

* `main/config.h`: `ROW_NUM` has a hardware-confirm TODO and WiFi fallback credentials remain `YOUR_SSID` / `YOUR_PASSWORD`. Runtime PC App configuration covers WiFi credentials, so this is acceptable if documented for bring-up.
* `components/display/display_device.c`: OLED portrait mirror values still have a hardware-verify TODO. This is expected because orientation needs physical validation.
* `main/app/keymap.h`: row/column physical mapping still needs final hardware validation. The code is intentionally conservative about unconfirmed right-side keys.
* `ai_app.c` / `translate_app.c`: HID typing output is ASCII-oriented and non-ASCII translation results are sent over CDC as backup. This matches current spec, but users should know Chinese translated output will not be typed through HID.
* `README.md` and `docs/OWNER_GUIDE.md` display as mojibake under default PowerShell output but decode correctly as UTF-8 when read with `-Encoding UTF8`. Not a code blocker, but keep UTF-8 tooling/settings consistent.
* `main/app/ai_app.c` / `components/ai_client/ai_client.c`: AI translation path uses large buffers (`result[2048]`, `post_data[4096]`, HTTP response heap up to 8192). Current `AI_STACK` is 8192. Build passes, but hardware testing should check AI task stack high-water mark and free heap during translation.
* `sdkconfig`: app is built with `CONFIG_COMPILER_OPTIMIZATION_DEBUG=y`, not size/release optimization. This is good for debugging, but it contributes to the near-full 1MB app partition.

### Verified Passing Checks

* `git diff --check` passed.
* `D:\anaconda3\python.exe -m py_compile pc_app/main.py` passed.
* PC App smoke test passed for prompt save success, simulated prompt save failure without in-memory mutation, and `STATE:WiFi:OK` parsing.
* `D:\anaconda3\python.exe -c "import fastapi, uvicorn, serial, pyperclip, PIL, pystray; ..."` passed.
* ESP-IDF build passed using the known local ESP-IDF v5.5.4 environment and generated `build/smartkb.bin`.
* Static search found no actual FreeRTOS task/queue API calls in device components except scheduler ownership and comments.
* Queue mapping is consistent across `main/config.h`, `main/task_table.c`, and `components/scheduler/scheduler.c`.
* PC App FastAPI smoke tests passed for status, RGB color/effect/brightness, WiFi config, API config, reboot, and prompt persistence when `CONFIG_DIR` is redirected to a writable temporary directory.
* WiFi API ownership search passed: base ESP-IDF WiFi calls remain under `components/wifi/`.
* Latest build reports `smartkb.bin` size `0xf6b70`; partition table is single factory app at 1MB with `0x9490` bytes, 4%, free.

### Size / Partition Notes

Current partition table:

```text
nvs       data nvs  0x9000  24K
phy_init  data phy  0xf000  4K
factory   app       0x10000 1M
```

Current `sdkconfig`:

```text
CONFIG_ESPTOOLPY_FLASHSIZE_2MB=y
CONFIG_PARTITION_TABLE_SINGLE_APP=y
CONFIG_COMPILER_OPTIMIZATION_DEBUG=y
CONFIG_LOG_DEFAULT_LEVEL_INFO=y
```

Conclusion: the binary fits today, but there is no meaningful growth room in
the 1MB factory app partition. If the project truly freezes features now, this
is acceptable for debug. If even one more sizable feature is planned, switch to
size optimization or a larger custom/single-app-large partition first.
