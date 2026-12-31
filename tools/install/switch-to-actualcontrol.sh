#!/bin/bash
# SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
# SPDX-License-Identifier: MIT
# Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
# Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
# Quit Orbit and Deskflow, move them out of /Applications (kept in
# ~/ActualControl-backups), start Actual Control.
set -euo pipefail
BACKUPS="$HOME/ActualControl-backups"

running() {
  pgrep -x "$1" >/dev/null || pgrep -x "$2-core" >/dev/null || pgrep -x "$2-drag-helper" >/dev/null
}
wait_until_stopped() {
  for ((i=0; i<40; ++i)); do running "$1" "$2" || return 0; sleep 0.25; done
}

for OLD in Orbit Deskflow; do
  ID=$(echo "$OLD" | tr '[:upper:]' '[:lower:]')
  if pgrep -x "$OLD" >/dev/null; then
    osascript -e 'with timeout of 15 seconds' -e "tell application \"$OLD\" to quit" -e 'end timeout' 2>/dev/null || true
  fi
  wait_until_stopped "$OLD" "$ID"
  for P in "$OLD" "$ID-core" "$ID-drag-helper"; do pkill -TERM -x "$P" 2>/dev/null || true; done
  wait_until_stopped "$OLD" "$ID"
  if running "$OLD" "$ID"; then
    echo "$OLD did not stop; it was not moved and Actual Control was not started." >&2
    exit 1
  fi
  if test -d "/Applications/$OLD.app"; then
    mkdir -p "$BACKUPS"
    mv "/Applications/$OLD.app" "$BACKUPS/$OLD-$(date +%Y%m%d-%H%M).app"
    echo "$OLD moved to $BACKUPS"
  fi
done
open -a "/Applications/Actual Control.app"
echo "Actual Control started"
