#!/usr/bin/env bash
set -euo pipefail

# Single central path-to-skill router (PreToolUse hook for Edit|Write).
# Keeps specialized hardware/web skills out of default context until touched.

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
  *ble_gatt.*|*wifi_ap.*|*ev2g_transport.*|*ev2g_ble_proto.*)
    require_skill ".claude/skills/transport-protocol/SKILL.md"
    ;;
esac

case "$file_path" in
  *main/*)
    require_skill ".claude/skills/hardware-hal/SKILL.md"
    ;;
  *web/*|*ev2g_http.*)
    require_skill ".claude/skills/embedded-web/SKILL.md"
    ;;
esac

exit 0
