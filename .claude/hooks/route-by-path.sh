#!/usr/bin/env bash
set -euo pipefail

# Single central path-to-skill router (PreToolUse hook for Edit|Write).
# Keeps specialized Wi-Fi, BLE, protocol, and hardware skills isolated per folder.

payload="$(cat || true)"
file_path="$(printf '%s' "$payload" | sed -n 's/.*"file_path"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' | head -n 1)"
session_id="$(printf '%s' "$payload" | sed -n 's/.*"session_id"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' | head -n 1)"

file_path="${file_path//\\//}"
session_id="${session_id:-default}"
seen_file="${TMPDIR:-/tmp}/ev2g-skills-seen-${session_id}.txt"
touch "$seen_file"

require_skill() {
  local skill="$1"
  if ! grep -Fxq "$skill" "$seen_file"; then
    echo "$skill" >> "$seen_file"
    echo "REQUIRED BEFORE EDITING ${file_path}: Read and follow ${skill}"
  fi
}

case "$file_path" in
  *lib/ev2g_rt/*|*telemetry_task.*)
    require_skill "lib/ev2g_rt/.claude/skills/threading-actor/SKILL.md"
    ;;
  *components/ev2g_transport_wifi/*)
    require_skill "components/ev2g_transport_wifi/.claude/skills/wifi-websocket/SKILL.md"
    require_skill ".claude/skills/transport-protocol/SKILL.md"
    ;;
  *components/ev2g_transport_ble/*)
    require_skill "components/ev2g_transport_ble/.claude/skills/ble-gatt/SKILL.md"
    require_skill ".claude/skills/transport-protocol/SKILL.md"
    ;;
  *components/ev2g_protocol/*|*ev2g_transport.*)
    require_skill ".claude/skills/transport-protocol/SKILL.md"
    ;;
  *main/*)
    require_skill ".claude/skills/hardware-hal/SKILL.md"
    ;;
  *web/*)
    require_skill ".claude/skills/embedded-web/SKILL.md"
    ;;
esac

exit 0
