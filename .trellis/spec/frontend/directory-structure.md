# Directory Structure

> How frontend code is organized in this project.

---

## Overview

SmartKB's current WebUI is the PC App control panel under `pc_app/static/`.
It is served by FastAPI from `pc_app/main.py` and intentionally stays as a
small static HTML/CSS/JS surface instead of a separate frontend build system.

---

## Directory Layout

```text
pc_app/
  main.py              # FastAPI app and PC/ESP32 bridge
  static/
    index.html         # WebUI entry point
    *.png              # bundled UI image assets
```

---

## Module Organization

Keep small PC App UI changes in `pc_app/static/index.html` unless a real
frontend build step is introduced deliberately. Do not add React/Vite/Tailwind
or another toolchain for simple dashboard/settings changes.

FastAPI owns asset delivery. If `index.html` references bundled images, fonts,
or other files under `pc_app/static/`, `create_app()` must mount that directory:

```python
app.mount("/static", StaticFiles(directory=STATIC_DIR), name="static")
```

HTML/CSS should then reference assets with absolute `/static/...` URLs:

```css
body {
  background-image: url("/static/webui-bg-16x9.png");
}
```

Using a relative asset path may appear to work from `/`, but it breaks when the
page is moved or loaded from another route. Missing the FastAPI static mount
causes packaged assets to 404 even though the file exists in the repo.

---

## Naming Conventions

Use descriptive lowercase asset filenames with hyphens, for example
`webui-bg-16x9.png`.

---

## Examples

* `pc_app/static/index.html` - current PC App dashboard UI.
* `pc_app/main.py:create_app()` - serves `index.html` and mounts static assets.
