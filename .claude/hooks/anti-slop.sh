#!/usr/bin/env bash
set -euo pipefail

# Deterministic hardware, threading, C safety & component-isolation check (0 tokens when clean).

check_file() {
  local file="$1"
  local failed=0

  [[ -f "$file" ]] || return 0

  case "$file" in
    components/ev2g_core/*|components/ev2g_protocol/*)
      if grep -nE '#include\s+[<"](esp_|driver/|freertos/|lwip/|hal/|nimble/|host/ble_|ev2g_wifi_transport|ev2g_ble_transport)' "$file"; then
        echo "LAYER ISOLATION VIOLATION in $file: core/protocol must remain 100% platform- and transport-agnostic."
        failed=1
      fi
      if grep -nE '\b(float|double)\b' "$file"; then
        echo "NUMERIC SAFETY VIOLATION in $file: use integer millivolts (uint32_t) in core/protocol, not float/double."
        failed=1
      fi
      ;;
    lib/ev2g_rt/src/ev2g_rt_os_freertos.c)
      ;;
    lib/ev2g_rt/*)
      if grep -nE '#include\s+[<"](freertos/|esp_)' "$file"; then
        echo "OS ABSTRACTION VIOLATION in $file: only ev2g_rt_os_freertos.c may include FreeRTOS/ESP headers."
        failed=1
      fi
      ;;
    components/ev2g_transport_wifi/*)
      if grep -nE '#include\s+[<"](ev2g_ble_transport|nimble/|host/ble_|services/gap/|services/gatt/)' "$file"; then
        echo "TRANSPORT ISOLATION VIOLATION in $file: ev2g_transport_wifi must never include BLE headers."
        failed=1
      fi
      ;;
    components/ev2g_transport_ble/*)
      if grep -nE '#include\s+[<"](ev2g_wifi_transport|esp_wifi|esp_http_server|esp_netif)' "$file"; then
        echo "TRANSPORT ISOLATION VIOLATION in $file: ev2g_transport_ble must never include Wi-Fi/HTTP headers."
        failed=1
      fi
      ;;
  esac

  case "$file" in
    *.c|*.h)
      if [[ "$file" != "lib/ev2g_rt/src/ev2g_rt_os_freertos.c" ]]; then
        if grep -nE '\bxTaskCreate(PinnedToCore)?\s*\(' "$file"; then
          echo "THREADING PATTERN VIOLATION in $file: raw xTaskCreate is banned; use lib/ev2g_rt ev2g_rt_actor_start()."
          failed=1
        fi
      fi
      if grep -nE '\bGPIO\.out\b' "$file"; then
        echo "HARDWARE SAFETY VIOLATION in $file: direct GPIO.out bit-fiddling is banned; use ev2g_hal_t / gpio_set_level."
        failed=1
      fi
      if grep -nE '\b(sprintf|strcpy|gets)\s*\(' "$file"; then
        echo "MEMORY SAFETY VIOLATION in $file: unbounded C string call banned; use snprintf/memcpy with explicit bounds."
        failed=1
      fi
      if grep -nE 'NETCONN_NOCOPY|R"=====' "$file"; then
        echo "EMBEDDED HYGIENE VIOLATION in $file: NETCONN_NOCOPY and inline HTML raw strings are banned."
        failed=1
      fi
      if grep -nE 'NOLINT|GCC diagnostic ignored' "$file"; then
        echo "ANTI-SLOP VIOLATION in $file: warning suppressions are banned; fix the root cause."
        failed=1
      fi
      ;;
  esac

  return $failed
}

status=0

if [[ "${1:-}" == "--all" ]]; then
  if [[ -d "build" ]]; then
    echo "REPO HYGIENE VIOLATION: build/ directory must not exist in source control."
    status=1
  fi
  while IFS= read -r -d '' f; do
    f="${f#./}"
    if ! check_file "$f"; then
      status=1
    fi
  done < <(find components lib main test sim -type f \( -name '*.c' -o -name '*.h' \) -print0 2>/dev/null)
  exit $status
fi

payload="$(cat || true)"
target="$(printf '%s' "$payload" | sed -n 's/.*"file_path"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' | head -n 1)"
target="${target//\\//}"
target="${target#./}"

if [[ -n "$target" ]]; then
  check_file "$target" || exit 2
fi
exit 0
