# WebUI final optimization and OLED coordination

## Goal

Prepare the final SmartKB presentation-oriented optimization while keeping
team ownership clear: the teammate owns OLED menu/animation work, and this
task focuses on WebUI / PC App improvements with minimal or no overlap with
OLED display code.

## What I already know

* User wants two final optimization tracks:
  * OLED display: add effects/animations so it feels more like a menu.
  * WebUI: add pose detection controls, a heatmap-like display, and other
    polish ideas.
* Team is collaborating through GitHub, so code changes should avoid files
  likely owned by the teammate's OLED work.
* Current WebUI is served by the PC App:
  * `pc_app/static/index.html` is the single static HTML/CSS/JS dashboard.
  * `pc_app/main.py` hosts FastAPI endpoints and bridges CDC serial protocol.
* Existing WebUI already supports:
  * connection / WiFi status via `/api/status`
  * WiFi config through `CFG:wifi:*`
  * AI config through `CFG:key` / `CFG:endpoint`
  * RGB color / effect / brightness through `RGB:*`
  * VibeCoding prompt slots
* Current CDC protocol has no confirmed command for pose enable/disable or
  keyboard heatmap/stat telemetry to PC App.
* Firmware currently publishes keyboard events to HID, stats, and display
  queues. Stats are available inside firmware through `stats_get_snapshot()`,
  but are not currently exposed to the PC App over CDC.
* `task_pose()` currently reads MPU6050 continuously, sends pose data to OLED,
  and triggers buzzer warnings when tilt exceeds threshold. No existing config
  flag for disabling pose/buzzer was found.
* To avoid OLED conflict, this task should not edit:
  * `components/display/*`
  * `main/app/display_app.*`
  * `main/app/translate_app.*`
  * OLED font / display rendering files

## Assumptions (temporary)

* WebUI work may edit `pc_app/main.py` and `pc_app/static/index.html`.
* If real pose toggle or heatmap telemetry is required, small firmware edits may
  be needed in CDC/config/stats/pose paths, but OLED files should remain
  untouched.
* Since this is a final competition polish pass, a demo-friendly UI can be more
  valuable than deep new firmware behavior if schedule is tight.

## Requirements (evolving)

* Keep WebUI changes visually polished and competition-demo friendly.
* Preserve existing WebUI functions: WiFi, AI config, prompts, RGB, system quit.
* Avoid touching OLED-owned files so teammate work can proceed in parallel.
* Add a clear WebUI surface for posture / pose detection.
* Add a heatmap-like visualization for keyboard activity or key usage.

## Candidate Scope Options

### Option A: WebUI-only demo polish

* Add pose detection card/toggle in WebUI as a local UI preference.
* Add a visual keyboard heatmap using local/demo data or client-side simulated
  activity.
* Pros: lowest merge risk, no firmware conflicts, good for presentation.
* Cons: pose toggle does not actually control firmware behavior; heatmap is not
  real device telemetry.

### Option B: Minimal firmware bridge for real controls (recommended if time allows)

* Add WebUI pose toggle endpoint in PC App.
* Add one CDC/CFG command for pose warning enable/disable.
* Add lightweight PC App state persistence.
* Add heatmap UI with either local session data or firmware-provided counts if
  a small telemetry command is feasible.
* Pros: real behavior, still avoids OLED files, better demo credibility.
* Cons: touches non-OLED firmware files and requires `idf.py build`.

### Option C: Full live dashboard telemetry

* Add live pose state, WPM, key counts, and per-key heatmap telemetry over CDC.
* Pros: strongest product story.
* Cons: highest firmware/protocol scope and merge risk for final pass.

## Acceptance Criteria (evolving)

* [ ] WebUI has a posture/pose detection section.
* [ ] WebUI has a keyboard heatmap or key-activity visualization.
* [ ] Existing WiFi / AI / prompts / RGB flows still work.
* [ ] OLED/display-owned files are not modified by this task.
* [ ] PC App Python syntax check passes.
* [ ] If firmware protocol changes are included, `idf.py build` passes or the
      exact build limitation is documented.

## Definition of Done

* Requirements confirmed with user before implementation.
* Relevant frontend / CDC specs are loaded before code edits.
* Focused code changes are made only in agreed files.
* Verification commands are run and results reported.
* Commit plan separates this WebUI task from any teammate OLED work.

## Out of Scope

* OLED animation/menu implementation by this agent unless explicitly reassigned.
* Editing display renderer, OLED font, or display app files.
* Replacing the static WebUI with React/Vite/Tailwind or another build system.
* Changing hardware wiring or keyboard matrix layout.

## Technical Notes

* Frontend spec confirms WebUI should remain under `pc_app/static/` for small
  dashboard/settings changes.
* CDC spec confirms current protocol is `CMD[:payload]\n` and routes RGB/CFG
  through app queues.
* Current WebUI polls `/api/status` every 2 seconds and restores cached RGB,
  WiFi SSID, and AI config state.
* Current PC App stores state in `%APPDATA%/SmartKB/smartkb_config.json`.
* Current pose warning behavior is implemented in `main/app/pose_app.c`, while
  display output is in `main/app/display_app.c`.
