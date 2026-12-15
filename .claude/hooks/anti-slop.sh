#!/usr/bin/env bash
set -euo pipefail

# Deterministic hardware & C anti-slop + HAL boundary check (0 tokens when clean).
# Usage:
#   .claude/hooks/anti-slop.sh --all   (CI / full repo scan)
#   .claude/hooks/anti-slop.sh         (Claude Code PostToolUse hook via stdin JSON)

check_file() {
  local file="$1"
  local failed=0

  [[ -f "$file" ]] || return 0

  case "$file" in
    components/ev2g_core/*)
      if grep -nE '#include\s+[<"](esp_|driver/|freertos/|lwip/|hal/)' "$file"; then
        echo "HAL BOUNDARY VIOLATION in $file: ev2g_core must not include ESP-IDF/FreeRTOS/lwIP headers."
        failed=1
      fi
      if grep -nE '\b(float|double)\b' "$file"; then
        echo "NUMERIC SAFETY VIOLATION in $file: use integer millivolts (uint32_t) in ev2g_core, not float/double."
        failed=1
      fi
      ;;
  esac

  case "$file" in
    *.c|*.h)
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
  done < <(find components main test sim -type f \( -name '*.c' -o -name '*.h' \) -print0 2>/dev/null)
  exit $status
fi

# Hook mode: parse file_path from stdin JSON without requiring jq
payload="$(cat || true)"
target="$(printf '%s' "$payload" | sed -n 's/.*"file_path"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' | head -n 1)"
target="${target//\\//}"
target="${target#./}"

if [[ -n "$target" ]]; then
  check_file "$target" || exit 2
fi
exit 0
