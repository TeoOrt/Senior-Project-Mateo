# EP Electric EV2G — ESP32 Controller

ESP32 firmware + embedded web control panel for monitoring battery State of Charge (SOC) via ADC and controlling Vehicle-to-Grid (EV2G) charge/grid and house-grid relays over a local Wi-Fi SoftAP.

## Architecture (Host-First Embedded / `poteto` Philosophy)

Hardware code is hard for humans and AI agents to verify if business logic is tangled directly with ESP-IDF registers. This repo enforces a strict boundary:

1. **`components/ev2g_core/`** — 100% pure C11 domain logic (battery SOC conversion, relay state machine, HTTP routing). **Zero ESP-IDF headers.** Compiles and runs on any laptop with GCC/Clang under AddressSanitizer + UBSan in milliseconds.
2. **`main/`** — Thin ESP32 hardware adapters only (`board_pins.h`, `esp32_hal.c`, `wifi_ap.c`, `http_server.c`, `app_main.c`). No business logic.
3. **`web/`** — Standalone HTML/CSS/JS embedded at build time via ESP-IDF `EMBED_TXTFILES`.
4. **`test/`** — Fake-HAL host test suite simulating GPIO relays, ADC voltages, and malformed HTTP requests without flashing a physical ESP32.
5. **`.claude/`** — Lean `poteto-mode` skills + deterministic hooks (path-based skill routing + zero-token anti-slop checks).

## Quick Commands

### Run Host Unit & Fake-HAL Tests (No ESP32 Required)
```bash
make test-host
```

### Run Anti-Slop & Architecture Boundary Checks
```bash
# POSIX / macOS / Linux / Git Bash
bash .claude/hooks/anti-slop.sh --all

# Windows PowerShell
powershell -ExecutionPolicy Bypass -File .claude/hooks/anti-slop.ps1 -All
```

### Build & Flash ESP32 Firmware (ESP-IDF v5.x)
```bash
idf.py set-target esp32
idf.py menuconfig   # Configure Wi-Fi SSID/password under "EV2G Configuration"
idf.py build
idf.py -p <PORT> flash monitor
```
