# brainstorm: optimize webui interface

## Goal

Redesign the existing WebUI so it feels cleaner, prettier, and more organized, using the provided soft anime/minimal watercolor references as visual direction while adapting the UI modules to the actual product needs.

## What I Already Know

* The user wants to optimize the WebUI because the current interface feels ugly.
* The visual reference uses a Japanese healing watercolor style: bright milky/ice white base, pale sky blue and lavender gradients, low saturation, soft overexposed lighting, decorative corners, and central whitespace for UI.
* The background direction should avoid people, text, complex patterns, high contrast, dark blocks, and hard shadows.
* The user accepts a design that is not a one-to-one copy of the references as long as it is reasonable, attractive, and organized.
* The actual WebUI is `pc_app/static/index.html`, a single static HTML file served by the FastAPI PC App.
* The PC App backend is `pc_app/main.py`, exposing existing APIs for status, WiFi config, AI config, prompt slots, RGB color/effect/brightness, reboot, and quit.
* Current UI is a dark, vertically stacked card layout. It can be improved substantially without changing protocol behavior.

## Assumptions (Temporary)

* The task targets the existing repository WebUI/PC app frontend rather than generating only a static mockup.
* The implementation should preserve current functional flows and improve visual presentation, layout hierarchy, and readability.
* The provided images can be used as design references, but the final UI should fit the actual SmartKB product context.
* A plain HTML/CSS/JS redesign is preferred over adding a frontend framework unless a later requirement needs one.

## Open Questions

* Final confirmation before implementation.

## Requirements (Evolving)

* Use a soft, bright, low-saturation visual system inspired by the provided images.
* Keep UI content organized and readable.
* Avoid overly dark panels, high contrast, heavy shadows, and cluttered decoration.
* Preserve existing WebUI functionality unless explicitly changed later.
* Keep existing API calls and endpoint behavior stable.
* Improve grouping for device status, WiFi, AI config, prompt shortcuts, and RGB controls.
* Implement Approach C as a lightweight full dashboard shell: top brand/status bar, left navigation, and organized main content sections.
* Keep the implementation in the existing static WebUI flow without adding a frontend framework.
* Add a dedicated overview/status summary area to make the page feel like a dashboard.
* Overview should summarize device connection, WiFi status, RGB selection, and VibeCoding prompt shortcuts.
* Use the provided background image as a project static asset, combined with CSS glass panels and responsive overlays.
* Use the provided anime image as a sidebar decoration and app icon source.
* Package the PC App as a shareable Windows `SmartKB.exe` with bundled static assets and custom exe/tray/web icon.

## Acceptance Criteria (Evolving)

* [ ] Main WebUI screen visually matches the chosen direction.
* [ ] Layout hierarchy is clearer than the current UI.
* [ ] Text remains readable on the light decorative background.
* [ ] Existing core controls/actions still work.
* [ ] Relevant frontend checks/build commands pass, or any blockers are documented.
* [ ] The redesign works from the existing FastAPI static file flow.
* [ ] Overview summary is present and updates from the same status data used by existing controls where applicable.
* [ ] Background image loads from the app's static assets and the UI remains readable over it.
* [ ] Sidebar decoration image loads from static assets.
* [ ] Web favicon, tray icon, and exe icon use the provided image.
* [ ] `pc_app/dist/SmartKB.exe` can be built with bundled static assets.

## Definition of Done (Team Quality Bar)

* Tests added/updated where appropriate.
* Lint/typecheck/build is green where available.
* Docs/notes updated if behavior changes.
* Rollout/rollback considered if risky.

## Out of Scope (Explicit)

* Reworking firmware behavior.
* Changing backend protocols unless UI requirements expose a necessary mismatch.
* Generating a new product brand identity unless required by the existing app.

## Technical Notes

* Task directory: `.trellis/tasks/06-26-optimize-webui-interface`
* Source references:
  * `C:\Users\lenovo\Desktop\webui-bg-16x9.png`
  * `C:\Users\lenovo\Desktop\webui-dashboard-16x9.png`
* Inspected `pc_app/static/index.html`: current UI is all-in-one HTML/CSS/JS, dark theme, stacked cards.
* Inspected `pc_app/main.py`: backend routes already cover the current UI workflows; redesign should avoid backend changes unless necessary.
* Inspected `pc_app/requirements.txt`: no frontend build toolchain; static HTML is the deployment path.

## Feasible Approaches

**Approach A: Soft Glass One-Page Dashboard (Recommended)**

* How it works: keep the current single HTML file and API calls, redesign it as a light responsive dashboard with watercolor background, translucent panels, clear sections, and better spacing.
* Pros: strong visual improvement, low backend risk, suitable for the small PC App control panel.
* Cons: less like a full product suite shell than the reference dashboard image.

**Approach B: Minimal Restyle**

* How it works: keep the current vertical card order and mostly rewrite CSS/colors.
* Pros: fastest and lowest risk.
* Cons: fixes prettiness but not much information architecture; may still feel like a settings list.

**Approach C: Full Sidebar Dashboard**

* How it works: add a top/side navigation shell like the reference image, with separate sections or anchored panels.
* Pros: most polished and app-like.
* Cons: heavier for a small local control panel; more layout complexity and mobile handling.

## User Preference Notes

* User is interested in Approach C and asked whether it is much more troublesome.
* Current judgment: Approach C is feasible in the existing single-file static WebUI if scoped as a dashboard shell with sidebar anchors/section switching, not a full multi-page frontend rewrite.
* User confirmed Approach C.
* User selected a dedicated overview/status summary area.
* User selected the combined background strategy: use the provided image plus CSS glass styling.
* User requested lower panel opacity so the background remains visible.
* User requested the hero title be shortened to "欢迎回来".
* User requested the sidebar bottom decoration and application icons use the provided anime image.
* User requested a shareable PC App executable.

## Decision (ADR-lite)

**Context**: The current PC App WebUI is visually outdated and uses a dark stacked-card layout. The user wants a prettier, organized interface inspired by soft watercolor dashboard references.

**Decision**: Build a lightweight full dashboard shell in `pc_app/static/index.html`: branded top area, sidebar navigation, dashboard-style content zones, soft watercolor/glass visual treatment, and responsive layout. Keep current FastAPI endpoints and single-file static deployment.

**Consequences**: The UI will look substantially more polished than a minimal restyle while avoiding the cost of a full SPA rewrite. Implementation must carefully handle mobile/compact layouts because a sidebar dashboard is heavier than the current vertical page.

## MVP Boundary Candidate

* Include: full dashboard shell, overview summary, current control modules, responsive layout, visual refresh, static background image asset, sidebar art asset, app icon assets, PyInstaller build path.
* Exclude by default: new backend endpoints, persisted RGB state beyond current UI runtime state, multi-page SPA routing, charts/history.

## Technical Approach

* Copy `C:\Users\lenovo\Desktop\webui-bg-16x9.png` into `pc_app/static/` as a bundled background asset.
* Rewrite `pc_app/static/index.html` structure and styling into a lightweight dashboard shell.
* Keep all JavaScript API calls on the current endpoints.
* Add client-side section navigation without introducing a frontend framework.
* Use responsive CSS to collapse the sidebar/dashboard layout on narrow screens.
* Mount `/static` in FastAPI so bundled assets load in both dev and packaged mode.
* Generate `webui-icon.ico` from the selected PNG and pass it to PyInstaller with `--icon`.
* Keep `build/`, `dist/`, and `*.spec` ignored; distribute `pc_app/dist/SmartKB.exe` as a local build artifact.
