#!/bin/bash
# SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
# SPDX-License-Identifier: MIT
# Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
# Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
# Update an installed Actual Control: quit it, install the new build, start it again.
# usage: update-actualcontrol.sh <ActualControl.zip> <sha256 of Actual Control.app/Contents/MacOS/actualcontrol-core>
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
if pgrep -x "Actual Control" >/dev/null; then
  osascript -e 'with timeout of 15 seconds' -e 'tell application "Actual Control" to quit' -e 'end timeout' 2>/dev/null || true
fi
for ((i=0; i<40; ++i)); do
  pgrep -x "Actual Control" >/dev/null || pgrep -x actualcontrol-core >/dev/null || break
  sleep 0.25
done
for P in "Actual Control" actualcontrol-core actualcontrol-drag-helper; do pkill -TERM -x "$P" 2>/dev/null || true; done
sleep 1
"$HERE/install-actualcontrol.sh" "$1" "$2"
open -a "/Applications/Actual Control.app"
for ((i=0; i<60; ++i)); do pgrep -x actualcontrol-core >/dev/null && break; sleep 0.5; done
pgrep -x actualcontrol-core >/dev/null && echo "Actual Control updated and running" || echo "Actual Control installed; it has not started yet" >&2
