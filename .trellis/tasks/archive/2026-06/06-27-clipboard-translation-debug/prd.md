# Clipboard Translation Debug Optimization

## Goal

Debug and optimize the existing clipboard translation flow: pressing Fn+T should request the PC clipboard, send the clipboard text to AI, show translation status on the OLED, then return the translated text to the PC clipboard.

This task is scoped to the translation pipeline. WebUI display/interface optimization is intentionally separate so another agent can work on `pc_app/static/index.html` without touching translation behavior.

## What I Already Know

* User wants Codex to work on clipboard translation while Claude Code works on WebUI display optimization.
* The project currently has one translation module/flow.
* Intended user flow: Fn+T -> get clipboard -> send to AI -> OLED shows status -> completion reminder on OLED -> translated result returns to PC clipboard.
* Existing firmware bindings:
  * `main/app/fn_actions.c` maps Fn+T to `fn_action_translate_mode()`.
  * Fn+T calls `translate_enter()` and sends CDC `CLIP` via `cdc_app_send_clip(ctx)`.
  * Fn+C also sends CDC `CLIP` through `fn_action_clipboard_translate()`.
* Existing CDC flow:
  * `main/app/cdc_app.c` sends `CLIP\n`.
  * PC App replies `OK:<clipboard>`, `EMPTY`, or `ERR:<reason>`.
  * `OK:<text>` is routed into `ctx->qhAiTranslate` as `ai_request_t`.
* Existing AI flow:
  * `main/app/ai_app.c` consumes `qhAiTranslate`, calls `ai_translate()`, sends `AI:<translated_text>\n` or `AI:err:<error>\n` back to PC over CDC.
  * It also calls `translate_on_result(result)`.
* Existing OLED flow:
  * `main/app/translate_app.c` writes line 0 directly with `Wait...`, `OK`, or `ERR`.
  * `main/app/cdc_app.c` also writes line 0 directly for clipboard status such as `CB:empt`, `CB:err`, and `PC:Off`.
  * `main/app/display_app.c` owns stable keyboard/WiFi display lines 5-9 and updates line 8 from `qhWifiDisplay`.
* Existing PC App flow:
  * `pc_app/main.py` handles incoming `CLIP` by reading `pyperclip.paste()` and sending `OK:<clean_text>`.
  * Incoming `AI:` messages are currently printed only; the code does not copy translated text back into the PC clipboard.
* Relevant specs:
  * `.trellis/spec/firmware/index.md`
  * `.trellis/spec/firmware/cdc-conventions.md`
  * `.trellis/spec/firmware/keyboard-conventions.md`
  * `.trellis/spec/firmware/i2c-display-conventions.md`

## Assumptions

* The MVP should preserve the current CDC text protocol unless a concrete bug requires extending it.
* WebUI static layout work should stay out of this task.
* PC App clipboard ownership is acceptable because firmware cannot directly write the host clipboard.
* OLED status strings must stay within the 8-character portrait line budget.

## Open Questions

* None for MVP implementation.

## Requirements

* Fn+T triggers the clipboard translation flow.
* Fn+C keeps the same clipboard translation behavior as Fn+T for this MVP.
* Fn+T and Fn+C share the same repaired clipboard translation pipeline.
* If a translation is already running, additional Fn+T/Fn+C triggers are ignored until the current request finishes.
* Firmware requests clipboard text from PC App over CDC.
* PC App sends clipboard content to firmware.
* Firmware sends text to AI translation logic.
* OLED shows short progress/result/error statuses during the translation flow.
* OLED uses a minimal stable status vocabulary:
  * `AI:run` while translation is in progress.
  * `AI:ok` when translated text has been returned to the PC clipboard path.
  * `AI:err` for translation failure.
  * `CB:emp` for empty clipboard.
  * `PC:Off` when the PC App does not answer the clipboard request.
* PC App receives translated text from firmware and writes it back to the system clipboard.
* Keep WebUI display/interface optimization out of this task.
* Translated output is copied only to the PC clipboard; firmware should not type the translated result through HID as part of this flow.

## Acceptance Criteria

* [ ] Pressing Fn+T sends `CLIP` to the PC App.
* [ ] Pressing Fn+C sends `CLIP` to the PC App and follows the same result handling as Fn+T.
* [ ] A second Fn+T/Fn+C press during `AI:run` does not queue another translation request.
* [ ] If clipboard has text, PC App sends `OK:<text>` to firmware.
* [ ] Firmware queues the text to `qhAiTranslate`.
* [ ] AI success sends `AI:<translated_text>` to the PC App.
* [ ] PC App copies the translated text into the system clipboard.
* [ ] Firmware does not auto-type translated output through HID.
* [ ] OLED shows `AI:run`, `AI:ok`, `AI:err`, `CB:emp`, or `PC:Off` as appropriate.
* [ ] OLED status text fits the 8-character display budget.
* [ ] Empty clipboard, PC offline, AI failure, and config/network errors show clear short status.
* [ ] WebUI layout files are not part of this task unless needed for non-visual translation status plumbing.

## Definition of Done

* Relevant firmware and PC App checks pass.
* CDC protocol behavior is documented if changed.
* OLED status strings fit the portrait display limit.
* Translation behavior is separated from WebUI display work.

## Out of Scope

* WebUI visual redesign or dashboard layout optimization.
* Adding multiple translation providers.
* Adding persistent translation history.
* Replacing the CDC protocol with another transport.
* Auto-pasting translated output into the active window.
* HID simulated typing of translated output.

## Decision (ADR-lite)

**Context**: Translation results can contain Chinese or other non-ASCII text. The existing HID typing helper is ASCII-oriented, while the PC App can reliably write Unicode text to the host clipboard.

**Decision**: Translation success writes the translated result back to the PC clipboard only. Do not auto-type through HID and do not auto-paste into the active window.

**Consequences**: This avoids incorrect output for Chinese text and prevents accidental paste into the wrong window. The user can manually paste from the clipboard after OLED shows success.

## Decision: Busy Trigger Handling

**Context**: A second trigger during an active AI request can queue stale clipboard text, overwrite result state, or confuse OLED feedback.

**Decision**: Ignore additional Fn+T/Fn+C triggers while translation is busy.

**Consequences**: The system stays predictable and avoids result races. The user can trigger again after `AI:ok` or `AI:err`.

## Technical Approach

* Keep Fn+T and Fn+C as clipboard translation entry points in `main/app/fn_actions.c`.
* Add/adjust a translation busy state in `main/app/translate_app.c` so trigger code can reject new requests while `AI:run`.
* Use minimal OLED statuses: `AI:run`, `AI:ok`, `AI:err`, `CB:emp`, `PC:Off`.
* In `main/app/ai_app.c`, stop HID typing translated output; return success through CDC only.
* In `pc_app/main.py`, handle `AI:<text>` by copying text to the system clipboard.
* Keep WebUI layout/static interface work out of scope.

## Technical Notes

* Likely firmware modules:
  * `main/app/fn_actions.c` - Fn+T/Fn+C trigger behavior.
  * `main/app/cdc_app.c` - `CLIP` request, `OK`/`EMPTY`/`ERR` routing, timeout display.
  * `main/app/ai_app.c` - AI request handling, CDC `AI:` result, optional HID typing.
  * `main/app/translate_app.c` - OLED translation status state.
  * `main/app/display_app.c` - only if line ownership/status conflicts need cleanup.
  * `components/ai_client/ai_client.c` - only if the AI request/response behavior itself is faulty.
* Likely PC App modules:
  * `pc_app/main.py` - serial protocol, clipboard read/write, `AI:` handling.
* Likely specs to load before implementation:
  * `.trellis/spec/firmware/cdc-conventions.md`
  * `.trellis/spec/firmware/keyboard-conventions.md`
  * `.trellis/spec/firmware/i2c-display-conventions.md`

## Progress Log

### 2026-06-27 Night Session

Status: in progress; do not archive yet.

What improved:

* `Fn+T` / `Fn+C` clipboard translation path was refactored toward the MVP:
  * Fn callbacks only request work and no longer perform slow OLED/CDC I/O.
  * CDC task owns the actual `CLIP\n` send and timeout tracking.
  * Translation status is state-based and rendered by the display task.
  * AI success returns over CDC as `AI:<text>` only; no HID typing/paste.
  * PC App minimal translation path copies `AI:<text>` into the host clipboard.
* Earlier runtime failures were narrowed and addressed:
  * Keyboard watchdog caused by slow Fn/OLED/CDC path was removed.
  * AI task stack overflow was reduced by moving large AI buffers to heap and increasing AI stack.
  * HTTPS TLS setup failure was fixed by attaching ESP-IDF certificate bundle in `ai_client`.
  * App partition overflow after enabling HTTPS certificate bundle was handled by switching to ESP-IDF large single-app partition.
  * Keyboard watchdog in `keyboard_scan()` was traced to long row-settle busy wait; `KEYBOARD_ROW_SETTLE_US` was reduced.
  * `CLIP` false timeout risk was reduced by removing the PC App post-connect 1s read gap and extending firmware CLIP timeout.
* User tested and confirmed the flow has advanced: AI now returns a translation result, but the translated result is wrong.

Known current issues / tomorrow's first checks:

* Translation result content is incorrect even though the pipeline reaches AI response.
  * Inspect the exact clipboard input sent by PC App (`OK:<text>`).
  * Inspect the exact JSON prompt/body produced by `build_request_json()`.
  * Verify `detect_language()` direction and `from_lang` / `to_lang` mapping in `ai_app.c`.
  * Confirm the returned `choices[0].message.content` is copied verbatim and not truncated or line-sanitized incorrectly.
* WiFi connection reportedly became unreliable.
  * Current session only added WiFi disconnect `reason` logging and did not change WiFi credentials/connection logic.
  * Next log should include `wifi: disconnected reason=<n>`; use that reason to distinguish wrong password, AP not found, auth failure, or router compatibility.
* Keep Claude Code WebUI work separate.
  * `pc_app/static/index.html` and WebUI state/UI changes are out of this task.
  * `pc_app/main.py` should only keep translation-protocol minimal changes unless coordinated.

Validation performed tonight:

* `D:\anaconda3\python.exe -m py_compile .\pc_app\main.py` passed after reducing `pc_app/main.py` changes to the translation minimum.
* `git diff --check` passed for the touched files that were checked incrementally.
* User reported compile success after partition adjustment and later runtime progress to an AI response.
