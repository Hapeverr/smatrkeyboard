# SmartKB AI chat mode

## Goal

Add a shortcut-triggered board-side AI chat action: pressing the chosen shortcut
asks the PC App for the current clipboard, sends that text to AI from the ESP32,
and returns the AI output to the PC App so it becomes the host clipboard
content. The ESP32 keeps a bounded 14-turn conversation history.

## What I already know

* User wants a new `AI_ACTION_CHAT` action and 14 rounds of multi-turn context.
* User proposed keeping 28 history entries, alternating user / assistant roles.
* User proposed increasing `MAX_POST_DATA_LEN` from `4096` to `16384`.
* User wants the PC App unchanged because current `AI:` CDC output is compatible.
* User wants `idf.py build` verification after implementation.
* User chose final AI shortcut mapping:
  * `Fn+T`: translate clipboard text.
  * `Fn+C`: explain selected code from clipboard.
  * `Fn+A`: summarize selected text from clipboard.
  * `Fn+Q`: AI chat with clipboard text.
* User explicitly confirmed the desired end-to-end behavior: press shortcut,
  read host clipboard, send clipboard text to AI, then return AI output to the
  host clipboard.
* Current `ai_action_t` has `TRANSLATE`, `EXPLAIN_CODE`, and `SUMMARIZE_TEXT`.
* Current `ai_client.c` builds one system message plus one user message with
  cJSON and calls DeepSeek `deepseek-chat`.
* Current `ai_app.c` has one generic `handle_ai_request()` path that already
  supports multiple non-translate actions through `ai_run_action()`.
* Current `cdc_app_send_clip(ctx)` is a compatibility wrapper for
  `AI_ACTION_TRANSLATE`; chat must use `cdc_app_send_clip_action(ctx,
  AI_ACTION_CHAT)` or the queued request will be translated instead of chatted.
* Current `cdc_app_send_clip_action()` and action validation checks treat
  `AI_ACTION_SUMMARIZE_TEXT` as the maximum valid action and must be updated.
* Current Fn actions live in `main/app/fn_actions.c`; the user's "file 5" code
  belongs there, not in `main/app/ai_app.c`.

## Assumptions (temporary)

* Chat mode should use the selected clipboard text as the next user turn.
* Chat result should still be returned over `AI:<text>` and copied by the PC App
  to the host clipboard.
* Chat history should be RAM-only and cleared by a local shortcut action, not
  persisted to NVS.
* No new PC App endpoint or CDC command is required for this MVP.
* The final feature uses `Fn+Q`, which maps to key matrix row 2 col 1.
* `Fn+A` maps to row 3 col 1. `Fn+C` maps to row 4 col 3. `Fn+T` maps to row 2
  col 5.

## Open Questions

* None.

## Requirements (evolving)

* Add `AI_ACTION_CHAT` to the firmware AI action enum.
* Add bounded chat history storage in `ai_client.c` with 28 entries of up to
  1023 bytes each, representing 14 user/assistant rounds.
* Add `chat_history_clear()` to the AI client public header.
* Add a chat system prompt: "You are a helpful assistant. Answer concisely in
  the user's language."
* Insert chat history messages between the system message and current user
  message when building chat JSON.
* Record successful chat user input and assistant output into history.
* Preserve existing translate, explain-code, and summarize-text behavior.
* Preserve the current PC App `AI:` result handling.
* Avoid direct CDC writes from Fn callbacks; use the existing CDC task request
  path.
* Bind `Fn+Q` to the chat action.
* Keep translation only on `Fn+T`.
* Bind `Fn+C` to the explain-code action.
* Bind `Fn+A` to the summarize-text action.
* Update WebUI shortcut descriptions so the displayed key map matches firmware.

## Acceptance Criteria (evolving)

* [x] Firmware builds with `idf.py build`.
* [x] `AI_ACTION_CHAT` is accepted by CDC and AI action validation logic.
* [x] Chat requests include prior chat history before the current user message.
* [x] Successful chat requests append user and assistant turns to history.
* [x] Chat history can be cleared from firmware code through
      `chat_history_clear()`.
* [x] Existing `AI_ACTION_TRANSLATE` still detects language and returns only
      translated text.
* [x] Existing `AI:<text>` CDC response path remains unchanged for the PC App.
* [x] Firmware code can request PC clipboard text for `AI_ACTION_CHAT` through
      the existing CDC action path.
* [x] The clipboard text is sent to AI with `AI_ACTION_CHAT`.
* [x] The AI result returns over `AI:<text>` and is copied to the host
      clipboard by the PC App.
* [x] `Fn+Q` is bound to `AI_ACTION_CHAT` through the Fn action dispatch path.
* [x] `Fn+T` is the only translation shortcut.
* [x] `Fn+C` is bound to `AI_ACTION_EXPLAIN_CODE`.
* [x] `Fn+A` is bound to `AI_ACTION_SUMMARIZE_TEXT`.
* [x] WebUI describes `Fn+T`, `Fn+C`, `Fn+A`, `Fn+Q`, and RGB `Fn+4`
      consistently with firmware.
* [x] WebUI describes RGB brightness shortcuts `Fn+=` and `Fn+-`.
* [x] No placeholder `TODO_ROW` / `TODO_COL` shortcut binding is introduced.

## Definition of Done

* Relevant firmware CDC / keyboard / AI specs are loaded before code edits.
* Implementation is limited to the agreed firmware files unless inspection
  proves another file is required.
* `idf.py build` is run, or any environment blocker is reported exactly.
* Task PRD and context files reflect the final decisions.

## Out of Scope

* PC App changes.
* NVS persistence for chat history.
* WebUI chat UI.
* Streaming responses.
* Long-term conversation management beyond the 28-entry RAM ring buffer.
* PC App UI changes.

## Technical Notes

* Likely files:
  * `main/config.h`
  * `components/ai_client/ai_client.c`
  * `components/ai_client/include/ai_client.h`
  * `main/app/ai_app.c`
  * `main/app/cdc_app.c`
  * `main/app/fn_actions.c`
* Relevant specs:
  * `.trellis/spec/firmware/cdc-conventions.md`
  * `.trellis/spec/firmware/keyboard-conventions.md`
* `main/app/ai_app.c` currently has a generic handler, so duplicating the whole
  translate handler may be unnecessary; the important part is routing and
  action-specific post-result state handling.
* `main/app/cdc_app.c` owns the pending AI action and currently resets it to
  `AI_ACTION_TRANSLATE` after each clipboard response.
* `main/app/fn_actions.c` binds Fn+Q at `{2, 1}` for AI chat, Fn+A at `{3, 1}`
  for text summary, Fn+C at `{4, 3}` for code explanation, and Fn+T at `{2, 5}`
  for translation.
* Verification run:
  * `git diff --check -- main/config.h components/ai_client/ai_client.c components/ai_client/include/ai_client.h main/app/ai_app.c main/app/cdc_app.c .trellis/tasks/07-05-smartkb-ai-chat-mode/prd.md`
  * `idf.py build` through the local ESP-IDF 5.5 activation command; build
    generated `build/smartkb.bin`.
  * After adding the Fn+Q binding, `git diff --check -- main/app/fn_actions.c
    .trellis/tasks/07-05-smartkb-ai-chat-mode/prd.md
    .trellis/spec/firmware/keyboard-conventions.md` passed, and `idf.py build`
    passed again.
  * After remapping AI shortcuts to Fn+T/Fn+C/Fn+A/Fn+Q, `git diff --check`
    passed for the touched shortcut/spec files, and `idf.py build` passed
    again.
  * After updating WebUI shortcut descriptions, `git diff --check --
    pc_app/static/index.html` passed.
  * After adding WebUI RGB brightness shortcut cards, `git diff --check --
    pc_app/static/index.html .trellis/tasks/07-05-smartkb-ai-chat-mode/prd.md`
    passed.

## Decision (ADR-lite)

**Context**: The user requested AI chat mode as a shortcut-triggered flow and
then chose `Fn+Q` as the trigger. The user also reassigned related AI shortcuts:
translation only on `Fn+T`, code explanation on `Fn+C`, and text summary on
`Fn+A`.

**Decision**: Bind all AI actions through the existing Fn action dispatch path:
`Fn+T` uses `AI_ACTION_TRANSLATE`, `Fn+C` uses `AI_ACTION_EXPLAIN_CODE`,
`Fn+A` uses `AI_ACTION_SUMMARIZE_TEXT`, and `Fn+Q` uses `AI_ACTION_CHAT`.

**Consequences**: All four AI shortcuts request the PC clipboard, run the
selected ESP32-side AI action, and return the AI result over the existing
`AI:<text>` clipboard path. No placeholder binding is committed.
