# Research: ESP-IDF Setup on Windows 11

- **Query**: ESP-IDF v5.x (latest stable v5) installation on Windows 11 — method, URLs, dependencies, idf.py workflow, IDE integration
- **Scope**: External (Espressif official docs, GitHub releases)
- **Date**: 2026-05-14

## Findings

### 1. Version Landscape (Critical Update)

**The current stable release is v6.0.1 (2026-04-27), NOT v5.x.** v5.5.4 is the latest v5.x bugfix release, but v6.0 is the `stable` branch that official docs now point to.

| Series | Latest Version | Status |
|--------|---------------|--------|
| v6.0   | **v6.0.1** (2026-04-27) | **Current stable** |
| v5.5   | v5.5.4 | Bugfix releases only, still supported |
| v5.4   | v5.4.4 | Bugfix releases only, still supported |
| v5.3   | v5.3.5 | Bugfix releases only (older) |

- GitHub releases: https://github.com/espressif/esp-idf/releases
- Each major/minor release is supported for 30 months (12 months "Service" + 18 months "Maintenance")
- For new projects, Espressif recommends the **latest stable** (currently v6.0.1)
- If the project requires v5.x specifically, **v5.5.4** is the latest v5.x release

### 2. Recommended Installation Method: Espressif Installation Manager (EIM)

This is the **only recommended method for v6.0+** and also works for v5.x. The old "Windows Installer" and manual setup approaches are now legacy.

#### 2a. Install EIM Itself

**Option A -- winget (fastest):**
```
# GUI version
winget install Espressif.EIM

# CLI version (for CI/CD, headless)
winget install Espressif.EIM-CLI
```

**Option B -- Download manually:**
- Download page: https://dl.espressif.com/dl/eim/
  - (Redirects to https://dl.espressif.cn/dl/eim/ for users in China)
- Choose online installer or offline installer
- Both GUI and CLI versions available

#### 2b. Install ESP-IDF via EIM

**GUI (recommended for most users):**
1. Open `eim` application
2. Click "Start Installation" under "New Installation"
3. Choose "Easy Installation" for latest stable with defaults
4. OR choose "Custom Installation" to pick a specific version (e.g., v5.5.4), customize paths, etc.

**CLI (recommended for automation):**
```
# Install latest stable
eim install

# Install specific version
eim install -i v5.4.2

# Interactive wizard for custom options
eim wizard
```

#### 2c. Activate ESP-IDF Environment

After installation, to use ESP-IDF in a terminal:

- **GUI**: Open EIM > "Manage Installations" > "Open Dashboard" > select version > "Open IDF Terminal"
- **Desktop shortcuts**: EIM creates shortcuts like `IDF_v5.4.2_Powershell` on the desktop
- **CLI**: Run `eim shell` to launch an activated shell

### 3. Prerequisites

EIM auto-checks and prompts installation of missing prerequisites. If automatic install fails, install manually:

| Dependency | Minimum Version | Download |
|-----------|----------------|----------|
| **Git** | Any recent | https://git-scm.com/install/windows |
| **Python** | 3.10+ | https://www.python.org/downloads/windows/ |

**Critical**: ESP-IDF build system does **NOT** support spaces in paths. Default install location is `C:\Espressif` or `%USERPROFILE%\Desktop\esp-idf`. Do NOT install under `C:\Program Files\`.

### 4. `idf.py` Workflow (Basic Commands)

All commands MUST be run in an activated ESP-IDF terminal (see 2c above).

#### 4a. Create a New Project

Copy an example project (recommended for beginners):
```
cd %userprofile%\esp
xcopy /e /i %IDF_PATH%\examples\get-started\hello_world hello_world
```

Or create from scratch (v6.0+):
```
idf.py create-project my_project
```

#### 4b. Set Target Chip

```
cd hello_world
idf.py set-target esp32        # or esp32s3, esp32c3, etc.
```

This clears any existing build/config and initializes for the target. The target can also be set via environment variable `IDF_TARGET`.

#### 4c. Configure (Optional)

```
idf.py menuconfig
```

Opens a terminal-based configuration menu (uses mconf-idf). Set project variables like Wi-Fi credentials, flash size, etc. `hello_world` runs with defaults.

#### 4d. Build

```
idf.py build
```

Compiles application + all ESP-IDF components, generates bootloader, partition table, and application `.bin` files in `build/` directory.

#### 4e. Flash to Device

```
idf.py -p COM3 flash
```

Replace `COM3` with the actual serial port. If `-p PORT` is omitted, `idf.py` attempts auto-detection.

`idf.py flash` also runs `build` automatically, so a separate `build` step is optional.

#### 4f. Monitor Serial Output

```
idf.py -p COM3 monitor
```

Launches IDF Monitor. Exit with `Ctrl+]`.

#### 4g. Combined Build + Flash + Monitor

```
idf.py -p COM3 build flash monitor
```

#### 4h. Full Clean Rebuild

```
idf.py fullclean build
```

#### 4i. Other Useful Commands

| Command | Purpose |
|---------|---------|
| `idf.py --help` | List all available commands |
| `idf.py size` | Show firmware size breakdown |
| `idf.py size-components` | Per-component size |
| `idf.py size-files` | Per-file size |
| `idf.py reconfigure` | Re-run CMake without cleaning |
| `idf.py erase-flash` | Erase entire flash |
| `idf.py set-target <target>` | Change target chip |
| `idf.py create-project <name>` | Create new project from template (v6.0+) |

### 5. IDE Integration Options

#### 5a. Visual Studio Code (Recommended)

**Extension**: "ESP-IDF" by Espressif (from VS Code Marketplace)

**Installation flow:**
1. Install VS Code
2. Install the "ESP-IDF" extension (`Ctrl+Shift+X` > search "ESP-IDF")
3. `Ctrl+Shift+P` > "ESP-IDF: Open ESP-IDF Installation Manager"
   - This launches EIM inside VS Code to install ESP-IDF + toolchain
   - In headless/SSH/WSL/Dev Containers environments, it uses `eim wizard` CLI instead of GUI
4. All EIM-installed versions are auto-detected via `eim_idf.json`
   - Windows default: `C:\Espressif\tools\eim_idf.json`
5. `Ctrl+Shift+P` > "ESP-IDF: Select Current ESP-IDF Version" to switch between installed versions
6. Verify setup: `Ctrl+Shift+P` > "ESP-IDF: Doctor Command"

**Features:**
- Build, flash, monitor from within VS Code
- Project creation wizard
- SDK configuration editor (menuconfig in VS Code)
- Debugging with OpenOCD/JTAG
- CMakeLists.txt editing support
- Heap tracing, application size analysis

**Documentation**: https://docs.espressif.com/projects/vscode-esp-idf-extension/en/latest/

#### 5b. Espressif-IDE (Eclipse-based)

**Standalone IDE** built on Eclipse CDT, specifically customized for ESP-IDF.

**Version compatibility:**
- Espressif-IDE v3.0+ supports ESP-IDF 5.x and above
- Espressif-IDE v2.12.1 is for ESP-IDF 4.x and earlier

**Features:**
- Auto-configuration of build environment variables
- Integrated toolchain configuration
- New Project Wizards with ESP-IDF examples
- LSP-based editor (syntax, navigation, completion)
- SDK configuration editor (menuconfig GUI)
- Integrated CMake editor
- UART and JTAG flashing
- OpenOCD debugging with pre-built configurations

**Documentation**: https://docs.espressif.com/projects/espressif-ide/en/latest/

### 6. Key URLs Summary

| Resource | URL |
|----------|-----|
| ESP-IDF Docs (stable) | https://docs.espressif.com/projects/esp-idf/en/stable/ |
| Windows Setup Guide | https://docs.espressif.com/projects/esp-idf/en/stable/esp32/get-started/windows-setup.html |
| Windows Start Project | https://docs.espressif.com/projects/esp-idf/en/stable/esp32/get-started/windows-start-project.html |
| EIM Download | https://dl.espressif.com/dl/eim/ |
| EIM Docs | https://docs.espressif.com/projects/idf-im-ui/en/latest/ |
| GitHub Releases | https://github.com/espressif/esp-idf/releases |
| VS Code Extension | https://docs.espressif.com/projects/vscode-esp-idf-extension/en/latest/ |
| Espressif-IDE (Eclipse) | https://docs.espressif.com/projects/espressif-ide/en/latest/ |
| Versions / Support Policy | https://github.com/espressif/esp-idf/blob/master/SUPPORT_POLICY.md |

### 7. Decision Guidance

| If you need... | Choose... |
|---------------|-----------|
| Latest features, new project | **ESP-IDF v6.0.1** |
| Stability, mature v5.x ecosystem | **ESP-IDF v5.5.4** (latest v5.x) |
| GUI installer, one-click setup | EIM GUI + "Easy Installation" |
| Automated CI/CD install | `winget install Espressif.EIM-CLI` then `eim install -i v5.5.4` |
| IDE with most features | VS Code + ESP-IDF Extension |
| Standalone IDE, no VS Code | Espressif-IDE v3.0+ |

## Caveats / Not Found

- **v6.0 is the current stable, not v5.5**: The user asked about v5.x, but v6.0.1 was released 2026-04-27. If there is a specific reason to stay on v5.x (e.g., a library dependency that hasn't been ported to v6.0), v5.5.4 is the latest v5.x release. Otherwise v6.0.1 should be used for a new project.
- **The "Windows Installer" (pre-v6.0)**: The old all-in-one installer that bundled ESP-IDF + tools + Python is LEGACY as of v6.0. EIM is the replacement. For v5.x, the old installer may still exist but EIM also supports v5.x.
- **`idf.py create-project`**: This command was introduced in v6.0. For v5.x, the recommended way to start a new project is to copy an example from `%IDF_PATH%\examples\`.
- **Path restriction**: ESP-IDF build system prohibits spaces in paths. This is a hard constraint across ALL versions.
- **ESP32 vs ESP32-S3**: The `set-target` command varies by chip. This project appears to target a smart keyboard, which may use ESP32-S3. Commands shown use `esp32` as the generic example; replace with the actual target chip.
