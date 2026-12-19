"""
SmartKB PC App — 桌面控制面板
─────────────────────────────
系统托盘常驻，自动检测 ESP32 插入/拔出。
提供本地 Web 配置页：API Key、RGB 灯光、设备状态。
通过 USB CDC 串口与 ESP32 通信，协议 CMD[:payload]\\n。

启动方式：
    python main.py              # 直接运行
    pyinstaller --onefile main.py  # 打包为 exe

依赖：pip install -r requirements.txt
"""

import os
import sys
import time
import json
import queue
import logging
import threading
import ctypes
from pathlib import Path
from urllib.parse import urlsplit

CONFIG_DIR = Path(os.getenv("APPDATA", Path(__file__).parent)) / "SmartKB"
CONFIG_FILE = CONFIG_DIR / "smartkb_config.json"
LOG_FILE = CONFIG_DIR / "smartkb.log"
logger = logging.getLogger("smartkb")

import serial
import serial.tools.list_ports
import pyperclip
from PIL import Image, ImageDraw
import pystray

import uvicorn
from fastapi import FastAPI, Request
from fastapi.responses import JSONResponse, FileResponse
from fastapi.staticfiles import StaticFiles

# PyInstaller compatibility: find static files in dev or packaged mode
if getattr(sys, 'frozen', False):
    BASE_DIR = Path(sys._MEIPASS)
else:
    BASE_DIR = Path(__file__).parent

# ── Constants ──────────────────────────────────────────────
ESP_VID = 0x303A
ESP_PID = 0x4002
BAUDRATE = 115200
WEB_PORT = 8520
SCAN_INTERVAL = 1.0      # COM port scan interval (seconds)
READ_TIMEOUT = 0.1        # serial read timeout
LINE_BUF_MAX = 512        # max bytes per line
HANDSHAKE_TIMEOUT = 0.4   # SmartKB CDC handshake timeout
SMARTKB_PING = "PING\n"
SMARTKB_PONG = "PONG:SmartKB"
SERIAL_PORT_OVERRIDE_KEY = "serial_port_override"
PROMPT_SLOT_COUNT = 3
PASTE_RESTORE_DELAY = 0.8

DEFAULT_PROMPTS = [
    "先确认当前仓库身份：读取 AGENTS.md、.trellis/tasks 当前任务、.trellis/workspace 最新 journal。\n"
    "如果当前仓库里确实存在相关 spec、workflow 或交接文档，再补读它们。\n"
    "最后只采用那些能被当前仓库文件印证的背景信息。",
    "请 review 当前改动，优先找 bug、行为回归、缺失测试和不符合项目规范的地方。",
    "请用教学方式解释我选中的这段代码，按执行流程讲清楚关键变量和函数调用。",
]

# ── Globals ────────────────────────────────────────────────
g_serial: serial.Serial | None = None
g_serial_lock = threading.Lock()
g_write_queue: queue.Queue = queue.Queue()
g_connected = False
g_port_name = ""
g_last_wifi_status = "--"
g_serial_port_override = ""
g_app: FastAPI | None = None  # set after FastAPI init
g_tray = None  # pystray.Icon, set after tray setup
g_prompt_lock = threading.Lock()
g_prompts = DEFAULT_PROMPTS.copy()

# State cache for WebUI state persistence
g_rgb_state = {"r": 255, "g": 20, "b": 147, "effect": "solid", "brightness": 2}
g_wifi_ssid = ""
g_ai_state = {"key_configured": False, "key_preview": "", "endpoint_configured": False, "endpoint_preview": ""}
g_pose_state = {"enabled": True, "last_status": "ready"}
g_heatmap_state = {"demo": False, "counts": {}}
g_ai_result_active = False
g_ai_result_chunks: list[str] = []


def _make_key_preview(key: str) -> str:
    """Mask API key for safe display: sk-...xY7Z"""
    if not key:
        return ""
    if len(key) <= 7:
        return key[:3] + "..."
    return key[:3] + "..." + key[-4:]


def normalize_api_key(value: str) -> str:
    """Normalize a user-entered API key before sending it to firmware."""
    key = (value or "").strip().strip('"').strip("'").strip()
    if key.startswith("Bearer "):
        key = key[7:].strip()
    return key


def normalize_endpoint(value: str) -> str:
    """Normalize a user-entered API endpoint before sending it to firmware."""
    endpoint = (value or "").strip().strip('"').strip("'").strip()
    while endpoint.startswith(":"):
        endpoint = endpoint[1:].strip()
    endpoint = endpoint.replace("https://:", "https://", 1)
    endpoint = endpoint.rstrip("/")
    if any(char.isspace() or ord(char) < 32 for char in endpoint):
        return ""
    try:
        url = urlsplit(endpoint)
        if url.scheme != "https" or not url.hostname or url.username is not None:
            return ""
    except ValueError:
        return ""
    if url.netloc.lower() == "api.deepseek.com" and "/chat/completions" not in url.path:
        return "https://api.deepseek.com/v1/chat/completions"
    return endpoint


def normalize_heatmap_key(value: str) -> str:
    """Map firmware key names to WebUI heatmap labels."""
    key = (value or "").strip()
    aliases = {
        "--": "",
        "Spc": "Space",
        "Bspc": "Bksp",
        "PgDn": "PgDown",
    }
    return aliases.get(key, key)


def _persist_state():
    """Persist current state cache to config JSON (call after any state change)."""
    data = read_config_data()
    data["state"] = {
        "rgb": g_rgb_state.copy(),
        "wifi_ssid": g_wifi_ssid,
        "ai": g_ai_state.copy(),
        "pose": g_pose_state.copy(),
        "heatmap": g_heatmap_state.copy(),
    }
    write_config_data(data)


def load_config():
    """Load PC App local config from JSON."""
    global g_prompts, g_serial_port_override, g_wifi_ssid

    if not CONFIG_FILE.exists():
        return

    try:
        data = read_config_data()
        prompts = data.get("prompts", [])

        if isinstance(prompts, list):
            merged = DEFAULT_PROMPTS.copy()
            for idx in range(min(PROMPT_SLOT_COUNT, len(prompts))):
                if isinstance(prompts[idx], str):
                    merged[idx] = prompts[idx]

            with g_prompt_lock:
                g_prompts = merged

        port_override = data.get(SERIAL_PORT_OVERRIDE_KEY, "")
        if isinstance(port_override, str):
            g_serial_port_override = port_override.strip()

        # Restore cached state for WebUI persistence
        state = data.get("state", {})
        if isinstance(state, dict):
            rgb = state.get("rgb")
            if isinstance(rgb, dict):
                g_rgb_state.update(rgb)
            ssid = state.get("wifi_ssid")
            if isinstance(ssid, str):
                g_wifi_ssid = ssid
            ai = state.get("ai")
            if isinstance(ai, dict):
                g_ai_state.update(ai)
            pose = state.get("pose")
            if isinstance(pose, dict):
                g_pose_state.update(pose)
            heatmap = state.get("heatmap")
            if isinstance(heatmap, dict):
                g_heatmap_state.update(heatmap)
    except Exception as e:
        logger.warning(f"Failed to load config: {e}")


def save_config():
    """Persist PC App local config to JSON."""
    with g_prompt_lock:
        data = read_config_data()
        data["prompts"] = g_prompts.copy()
        data[SERIAL_PORT_OVERRIDE_KEY] = g_serial_port_override

    write_config_data(data)


def read_config_data() -> dict:
    """Read PC App config and return an object, preserving unknown fields."""
    if not CONFIG_FILE.exists():
        return {}

    try:
        data = json.loads(CONFIG_FILE.read_text(encoding="utf-8"))
        return data if isinstance(data, dict) else {}
    except Exception as e:
        logger.warning(f"Failed to read config: {e}")
        return {}


def write_config_data(data: dict):
    """Persist already-prepared config data to JSON."""
    CONFIG_DIR.mkdir(parents=True, exist_ok=True)
    CONFIG_FILE.write_text(
        json.dumps(data, ensure_ascii=False, indent=2),
        encoding="utf-8",
    )


def get_prompt_slot(slot: int) -> str | None:
    """Return configured prompt text for a 1-based slot."""
    if slot < 1 or slot > PROMPT_SLOT_COUNT:
        return None

    with g_prompt_lock:
        return g_prompts[slot - 1]


def press_ctrl_v():
    """Simulate Ctrl+V on Windows without adding another dependency."""
    if os.name != "nt":
        logger.warning("Prompt paste requested on non-Windows host")
        return False

    user32 = ctypes.windll.user32
    vk_control = 0x11
    vk_v = 0x56
    keyeventf_keyup = 0x0002

    user32.keybd_event(vk_control, 0, 0, 0)
    user32.keybd_event(vk_v, 0, 0, 0)
    user32.keybd_event(vk_v, 0, keyeventf_keyup, 0)
    user32.keybd_event(vk_control, 0, keyeventf_keyup, 0)
    return True


def restore_clipboard_later(previous: str, inserted: str):
    """Restore clipboard only if it still contains our inserted prompt."""
    time.sleep(PASTE_RESTORE_DELAY)
    try:
        if pyperclip.paste() == inserted:
            pyperclip.copy(previous)
    except Exception as e:
        logger.warning(f"Failed to restore clipboard: {e}")


def paste_prompt_slot(slot: int) -> bool:
    """Copy a configured prompt slot and paste it into the active window."""
    prompt = get_prompt_slot(slot)
    if not prompt:
        logger.warning(f"Prompt slot {slot} is empty or invalid")
        return False

    try:
        previous = pyperclip.paste()
        pyperclip.copy(prompt)
        if not press_ctrl_v():
            if pyperclip.paste() == prompt:
                pyperclip.copy(previous)
            return False
        threading.Thread(
            target=restore_clipboard_later,
            args=(previous, prompt),
            daemon=True,
        ).start()
        logger.info(f"Pasted VibeCoding prompt slot {slot}")
        return True
    except Exception as e:
        logger.error(f"Failed to paste prompt slot {slot}: {e}", exc_info=True)
        return False


# ═══════════════════════════════════════════════════════════
# Serial Monitor Thread
# ═══════════════════════════════════════════════════════════

def smartkb_handshake(ser: serial.Serial) -> bool:
    """Return true when an open serial port responds as SmartKB CDC."""
    deadline = time.monotonic() + HANDSHAKE_TIMEOUT
    line_buf = bytearray()

    try:
        ser.reset_input_buffer()
        ser.reset_output_buffer()
        ser.write(SMARTKB_PING.encode("ascii"))
    except (serial.SerialException, OSError) as e:
        logger.info(f"Handshake write failed on {ser.port}: {e}")
        return False

    while time.monotonic() < deadline:
        try:
            data = ser.read(ser.in_waiting or 1)
        except (serial.SerialException, OSError) as e:
            logger.info(f"Handshake read failed on {ser.port}: {e}")
            return False

        if not data:
            continue

        for b in data:
            if b == ord('\n'):
                line = bytes(line_buf).decode("utf-8", errors="replace").rstrip("\r")
                line_buf.clear()
                if line == SMARTKB_PONG:
                    return True
            elif len(line_buf) < LINE_BUF_MAX:
                line_buf.append(b)

    return False


def open_verified_smartkb_port(port_name: str) -> serial.Serial | None:
    """Open a candidate port and keep it only if the SmartKB handshake passes."""
    try:
        ser = serial.Serial(port_name, BAUDRATE, timeout=READ_TIMEOUT)
    except (serial.SerialException, OSError) as e:
        logger.info(f"Skipping unavailable port {port_name}: {e}")
        return None

    if smartkb_handshake(ser):
        return ser

    logger.info(f"Port {port_name} did not answer SmartKB handshake")
    try:
        ser.close()
    except Exception:
        pass
    return None


def iter_candidate_ports() -> list[str]:
    """Return manual override first, then Espressif VID/PID candidates."""
    candidates: list[str] = []
    if g_serial_port_override:
        candidates.append(g_serial_port_override)

    for port in serial.tools.list_ports.comports():
        if port.vid == ESP_VID and port.pid == ESP_PID:
            if port.device not in candidates:
                candidates.append(port.device)

    return candidates


def find_esp32_port() -> serial.Serial | None:
    """Find and open the SmartKB CDC port using PING/PONG detection."""
    for port_name in iter_candidate_ports():
        ser = open_verified_smartkb_port(port_name)
        if ser is not None:
            return ser
    return None


def serial_monitor_loop():
    """Background thread: find ESP32, connect, process CDC protocol."""
    global g_serial, g_connected, g_port_name, g_last_wifi_status

    line_buf = bytearray()

    while True:
        # ── Not connected: scan for ESP32 ──
        if g_serial is None or not g_serial.is_open:
            ser = find_esp32_port()
            if ser:
                g_serial = ser
                g_connected = True
                g_port_name = ser.port or ""
                line_buf.clear()
                print(f"[SmartKB] 已连接 {g_port_name}")
                continue
            else:
                g_connected = False
                g_port_name = ""
                time.sleep(SCAN_INTERVAL)
            continue

        # ── Connected: process incoming bytes ──
        try:
            # Write any queued outgoing commands
            try:
                while True:
                    cmd = g_write_queue.get_nowait()
                    g_serial.write(cmd.encode() if isinstance(cmd, str) else cmd)
            except queue.Empty:
                pass

            # Read incoming bytes
            data = g_serial.read(g_serial.in_waiting or 1)
            if data:
                for b in data:
                    if b == ord('\n'):
                        line = bytes(line_buf).decode('utf-8', errors='replace').rstrip('\r')
                        line_buf.clear()
                        if line:
                            handle_esp32_message(line)
                    elif len(line_buf) < LINE_BUF_MAX:
                        line_buf.append(b)
                    # else: silently drop overflow bytes

        except (serial.SerialException, OSError):
            # ESP32 unplugged or port error
            print(f"[SmartKB] 断开 {g_port_name}")
            try:
                g_serial.close()
            except Exception:
                pass
            g_serial = None
            g_connected = False
            g_port_name = ""
            time.sleep(SCAN_INTERVAL)

        time.sleep(0.01)  # 10ms tick


def handle_esp32_message(line: str):
    """Parse and respond to ESP32 CDC commands."""
    global g_last_wifi_status, g_ai_result_active, g_ai_result_chunks

    if line == SMARTKB_PONG:
        return

    if line == "CLIP":
        # ESP32 requests clipboard content
        try:
            text = pyperclip.paste()
            if text and text.strip():
                # Replace newlines with spaces for single-line protocol
                clean = text.replace('\n', ' ').replace('\r', '')
                send_to_esp32(f"OK:{clean}")
                logger.info("Responded to CLIP with clipboard text")
            else:
                send_to_esp32("EMPTY")
                logger.info("Responded to CLIP with EMPTY")
        except Exception:
            send_to_esp32("ERR:clipboard")
            logger.exception("Failed to read clipboard for CLIP")

    elif line.startswith("STATE:"):
        # ESP32 status update — supported formats:
        #   STATE:WiFi:OK[:SSID]
        #   STATE:RGB:R,G,B:effect:brightness  (reserved, firmware not sending yet)
        #   STATE:AI:configured/no_key/no_endpoint  (reserved)
        parts = line.split(":", 1)
        if len(parts) > 1:
            payload = parts[1]
            if payload.startswith("WiFi:"):
                g_last_wifi_status = payload
                wifi_parts = payload.split(":", 2)
                if len(wifi_parts) > 2 and wifi_parts[1] == "OK" and wifi_parts[2]:
                    g_wifi_ssid = wifi_parts[2]
                    _persist_state()
            elif payload.startswith("RGB:"):
                # Future: firmware reports RGB state change, could update cache
                g_last_wifi_status = payload
            elif payload.startswith("AI:"):
                # Future: firmware reports AI config status
                g_last_wifi_status = payload
            elif payload.startswith("POSE:"):
                pose_value = payload.split(":", 1)[1].strip().lower()
                if pose_value in {"on", "enabled", "1", "true"}:
                    g_pose_state["enabled"] = True
                    g_pose_state["last_status"] = "enabled"
                elif pose_value in {"off", "disabled", "0", "false"}:
                    g_pose_state["enabled"] = False
                    g_pose_state["last_status"] = "disabled"
                else:
                    g_pose_state["last_status"] = pose_value or "unknown"
                _persist_state()
            elif payload.startswith("KEY:"):
                key_name = normalize_heatmap_key(payload.split(":", 1)[1])
                if key_name:
                    counts = g_heatmap_state.setdefault("counts", {})
                    counts[key_name] = int(counts.get(key_name, 0)) + 1
            else:
                g_last_wifi_status = payload

    elif line == "AI:begin":
        g_ai_result_active = True
        g_ai_result_chunks = []
        logger.info("AI result stream started")

    elif line.startswith("AI:chunk:"):
        chunk = line[len("AI:chunk:"):]
        if g_ai_result_active:
            g_ai_result_chunks.append(chunk)
        else:
            logger.warning("Ignoring AI chunk without AI:begin")

    elif line == "AI:end":
        if not g_ai_result_active:
            logger.warning("Ignoring AI:end without AI:begin")
            return

        result = "".join(g_ai_result_chunks)
        g_ai_result_active = False
        g_ai_result_chunks = []
        try:
            pyperclip.copy(result)
            print("[SmartKB] AI result copied to clipboard")
            logger.info("AI streamed result copied to clipboard")
        except Exception as e:
            print(f"[SmartKB] AI clipboard write failed: {e}")
            logger.error(f"AI clipboard write failed: {e}", exc_info=True)

    elif line.startswith("AI:"):
        result = line[3:]
        if result.startswith("err:"):
            g_ai_result_active = False
            g_ai_result_chunks = []
            print(f"[SmartKB] AI error: {result[4:]}")
            logger.warning(f"AI action failed: {result[4:]}")
            return

        try:
            pyperclip.copy(result)
            print("[SmartKB] AI result copied to clipboard")
            logger.info("AI result copied to clipboard")
        except Exception as e:
            print(f"[SmartKB] AI clipboard write failed: {e}")
            logger.error(f"AI clipboard write failed: {e}", exc_info=True)

    elif line.startswith("PROMPT:"):
        try:
            slot = int(line.split(":", 1)[1])
        except ValueError:
            print(f"[SmartKB] invalid prompt command: {line}")
            return
        if not paste_prompt_slot(slot):
            print(f"[SmartKB] prompt slot {slot} paste failed")

    else:
        # Unknown message from ESP32
        print(f"[SmartKB] ESP32 →: {line}")


def send_to_esp32(cmd: str):
    """Thread-safe: enqueue a command to send to ESP32."""
    g_write_queue.put(cmd + "\n")


# ═══════════════════════════════════════════════════════════
# FastAPI Web Server
# ═══════════════════════════════════════════════════════════

STATIC_DIR = BASE_DIR / "static"


def create_app() -> FastAPI:
    app = FastAPI(title="SmartKB Control Panel", docs_url=None, redoc_url=None)
    app.mount("/static", StaticFiles(directory=STATIC_DIR), name="static")

    @app.get("/")
    async def index():
        return FileResponse(STATIC_DIR / "index.html")

    @app.get("/api/status")
    async def api_status():
        """Return ESP32 connection, WiFi, RGB, and AI config status."""
        return {
            "connected": g_connected,
            "port": g_port_name,
            "port_override": g_serial_port_override,
            "wifi": g_last_wifi_status,
            "rgb": g_rgb_state,
            "wifi_ssid": g_wifi_ssid,
            "ai": g_ai_state,
            "pose": g_pose_state,
            "heatmap": g_heatmap_state,
        }

    @app.get("/api/prompts")
    async def api_prompts():
        """Return VibeCoding prompt slots."""
        with g_prompt_lock:
            return {"prompts": g_prompts.copy()}

    @app.post("/api/prompts")
    async def api_save_prompts(request: Request):
        """Persist VibeCoding prompt slots: {"prompts":[...]}"""
        try:
            data = await request.json()
            prompts = data.get("prompts", [])
            if not isinstance(prompts, list):
                return JSONResponse({"ok": False, "error": "invalid prompts"}, 400)

            merged = DEFAULT_PROMPTS.copy()
            for idx in range(min(PROMPT_SLOT_COUNT, len(prompts))):
                if isinstance(prompts[idx], str):
                    merged[idx] = prompts[idx]

            with g_prompt_lock:
                g_prompts[:] = merged
            save_config()
            return {"ok": True}
        except Exception as e:
            logger.error(f"Failed to save prompts: {e}", exc_info=True)
            return {"ok": False, "error": str(e)}

    @app.post("/api/rgb")
    async def api_rgb(request: Request):
        """Send RGB color to ESP32: {"r":255,"g":128,"b":0}"""
        try:
            data = await request.json()
            r = int(data.get("r", 255))
            g = int(data.get("g", 255))
            b = int(data.get("b", 255))
            send_to_esp32(f"RGB:{r},{g},{b}")
            g_rgb_state["r"] = r
            g_rgb_state["g"] = g
            g_rgb_state["b"] = b
            _persist_state()
            return {"ok": True}
        except Exception as e:
            return {"ok": False, "error": str(e)}

    @app.post("/api/rgb/effect")
    async def api_rgb_effect(request: Request):
        """Set RGB effect: {"effect":"solid|breath|blink|off"}"""
        try:
            data = await request.json()
            effect = data.get("effect", "solid")
            valid = {"solid", "breath", "blink", "off"}
            if effect not in valid:
                return JSONResponse({"ok": False, "error": "invalid effect"}, 400)
            send_to_esp32(f"RGB:effect:{effect}")
            g_rgb_state["effect"] = effect
            _persist_state()
            return {"ok": True}
        except Exception as e:
            return {"ok": False, "error": str(e)}

    @app.post("/api/rgb/brightness")
    async def api_rgb_brightness(request: Request):
        """Set RGB brightness: {"value":0-10}"""
        try:
            data = await request.json()
            val = int(data.get("value", 10))
            val = max(0, min(10, val))
            send_to_esp32(f"RGB:bright:{val}")
            g_rgb_state["brightness"] = val
            _persist_state()
            return {"ok": True}
        except Exception as e:
            return {"ok": False, "error": str(e)}

    @app.post("/api/wifi")
    async def api_wifi(request: Request):
        """Send WiFi config to ESP32: {"type":"ssid|pwd","value":"..."}"""
        global g_wifi_ssid
        try:
            data = await request.json()
            cfg_type = data.get("type", "")
            value = data.get("value", "")
            if cfg_type == "ssid":
                send_to_esp32(f"CFG:wifi:ssid:{value}")
                g_wifi_ssid = value
                _persist_state()
            elif cfg_type == "pwd":
                send_to_esp32(f"CFG:wifi:pwd:{value}")
            else:
                return JSONResponse({"ok": False, "error": "unknown type"}, 400)
            return {"ok": True}
        except Exception as e:
            return {"ok": False, "error": str(e)}

    @app.post("/api/reboot")
    async def api_reboot():
        """Send reboot command to ESP32."""
        send_to_esp32("REBOOT")
        return {"ok": True, "message": "ESP32 is restarting..."}

    @app.post("/api/pose")
    async def api_pose(request: Request):
        """Set posture warning state: {"enabled": true|false}."""
        try:
            data = await request.json()
            enabled = bool(data.get("enabled", True))
            send_to_esp32(f"POSE:{'on' if enabled else 'off'}")
            g_pose_state["enabled"] = enabled
            g_pose_state["last_status"] = "enabled" if enabled else "disabled"
            _persist_state()
            return {"ok": True, "pose": g_pose_state}
        except Exception as e:
            return {"ok": False, "error": str(e)}

    @app.post("/api/heatmap/reset")
    async def api_heatmap_reset():
        """Reset local keyboard heatmap counts."""
        g_heatmap_state["counts"] = {}
        _persist_state()
        return {"ok": True, "heatmap": g_heatmap_state}

    @app.post("/api/config")
    async def api_config(request: Request):
        """Send config to ESP32: {"type":"key|endpoint","value":"..."}"""
        try:
            data = await request.json()
            cfg_type = data.get("type", "")
            value = data.get("value", "")
            if cfg_type == "key":
                value = normalize_api_key(value)
                if not value.startswith("sk-"):
                    return JSONResponse({"ok": False, "error": "invalid api key"}, 400)
                send_to_esp32(f"CFG:key:{value}")
                g_ai_state["key_configured"] = bool(value)
                g_ai_state["key_preview"] = _make_key_preview(value)
                _persist_state()
            elif cfg_type == "endpoint":
                value = normalize_endpoint(value)
                if not value:
                    return JSONResponse({"ok": False, "error": "endpoint must use HTTPS"}, 400)
                send_to_esp32(f"CFG:endpoint:{value}")
                g_ai_state["endpoint_configured"] = bool(value)
                g_ai_state["endpoint_preview"] = value[:50] if value else ""
                _persist_state()
            else:
                return JSONResponse({"ok": False, "error": "unknown type"}, 400)
            return {"ok": True}
        except Exception as e:
            return {"ok": False, "error": str(e)}

    @app.post("/api/quit")
    async def api_quit():
        """Shut down the entire PC App (tray + web server)."""
        def _stop():
            time.sleep(0.5)  # let the response go out first
            if g_tray:
                g_tray.stop()
            os._exit(0)
        threading.Thread(target=_stop, daemon=True).start()
        return {"ok": True, "message": "SmartKB is shutting down..."}

    return app


def run_web_server():
    """Thread target: start uvicorn. Retries on port-in-use."""
    global g_app
    logger.info("Web server thread starting...")
    try:
        g_app = create_app()
    except Exception as e:
        logger.error(f"Failed to create FastAPI app: {e}", exc_info=True)
        return

    import asyncio
    for attempt in range(15):
        try:
            logger.info(f"Binding to port {WEB_PORT} (attempt {attempt+1})...")
            config = uvicorn.Config(g_app, host="127.0.0.1", port=WEB_PORT,
                                    log_level="info", log_config=None)
            server = uvicorn.Server(config)
            server.run()
            break
        except (OSError, asyncio.TimeoutError) as e:
            logger.warning(f"Port busy, retry {attempt+1}/15: {e}")
            time.sleep(1)
        except Exception as e:
            logger.error(f"Web server fatal error: {e}", exc_info=True)
            break


# ═══════════════════════════════════════════════════════════
# System Tray
# ═══════════════════════════════════════════════════════════

def create_tray_icon():
    """Load the WebUI icon for the system tray, with a generated fallback."""
    icon_path = STATIC_DIR / "webui-icon.png"
    if icon_path.exists():
        try:
            return Image.open(icon_path).convert("RGBA").resize((64, 64))
        except Exception as e:
            logger.warning(f"Failed to load tray icon {icon_path}: {e}")

    img = Image.new("RGB", (64, 64), (26, 26, 46))
    draw = ImageDraw.Draw(img)
    # Keyboard body
    draw.rounded_rectangle([4, 10, 60, 54], radius=6, fill=(0, 212, 255))
    # Key rows
    for row_y in range(18, 47, 10):
        for col_x in range(10, 55, 8):
            draw.rounded_rectangle([col_x, row_y, col_x + 6, row_y + 6],
                                   radius=1, fill=(26, 26, 46))
    return img


def open_settings():
    """Open the web config page in default browser."""
    import webbrowser
    try:
        webbrowser.open(f"http://127.0.0.1:{WEB_PORT}")
    except Exception:
        os.startfile(f"http://127.0.0.1:{WEB_PORT}")  # Windows fallback


def quit_app(tray_icon):
    """Stop the tray icon and exit."""
    tray_icon.stop()
    os._exit(0)


def setup_tray():
    """Create and return the tray icon (blocking run in main thread)."""
    icon = create_tray_icon()

    menu = pystray.Menu(
        pystray.MenuItem("⚙️ 设置", lambda: open_settings(), default=True),
        pystray.MenuItem("📡 状态",
            pystray.Menu(
                pystray.MenuItem(
                    lambda icon: f"ESP32: {'已连接 ' + g_port_name if g_connected else '未连接'}",
                    None, enabled=False),
                pystray.MenuItem(
                    lambda icon: f"WiFi: {g_last_wifi_status}",
                    None, enabled=False),
            )),
        pystray.Menu.SEPARATOR,
        pystray.MenuItem("❌ 退出", quit_app),
    )

    global g_tray
    g_tray = pystray.Icon("smartkb", icon, "SmartKB", menu)
    return g_tray


# ═══════════════════════════════════════════════════════════
# Entry Point
# ═══════════════════════════════════════════════════════════

def main():
    CONFIG_DIR.mkdir(parents=True, exist_ok=True)
    logging.basicConfig(
        filename=str(LOG_FILE),
        encoding="utf-8",
        level=logging.INFO,
        format="%(asctime)s [%(levelname)s] %(message)s",
    )
    logger.info("=" * 40)
    logger.info("SmartKB PC App starting...")
    logger.info(f"Web panel: http://127.0.0.1:{WEB_PORT}")
    logger.info("=" * 40)

    load_config()

    # Start serial monitor in background
    serial_thread = threading.Thread(target=serial_monitor_loop, daemon=True)
    serial_thread.start()
    logger.info("Serial monitor thread started")

    # Start web server in background
    web_thread = threading.Thread(target=run_web_server, daemon=True)
    web_thread.start()
    logger.info("Web server thread started")

    # System tray (blocking — runs in main thread)
    tray = setup_tray()
    logger.info("System tray ready, entering main loop")
    tray.run()


if __name__ == "__main__":
    main()
