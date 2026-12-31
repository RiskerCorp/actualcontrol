#!/bin/bash
# SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
# SPDX-License-Identifier: MIT
# Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
# Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
# Stage Actual Control.app in /Applications. Settings come from Orbit (the app
# copies them itself at its first start) or, without Orbit, from Deskflow.
# The old app keeps running; switch-to-actualcontrol.sh does the swap.
# usage: install-actualcontrol.sh <ActualControl.zip> <expected actualcontrol-core sha256>
set -euo pipefail
ZIP=$1
EXPECTED_CORE=$2
WORK=$(mktemp -d /tmp/actualcontrol-install.XXXXXX)
NEW_APP="$WORK/Actual Control.app"
APP="/Applications/Actual Control.app"

ditto -x -k "$ZIP" "$WORK"
codesign --verify --deep --strict "$NEW_APP"
test "$(shasum -a 256 "$NEW_APP/Contents/MacOS/actualcontrol-core" | awk '{print $1}')" = "$EXPECTED_CORE"
if test -d "$APP"; then mv "$APP" "$WORK/Actual Control-old.app"; fi
ditto "$NEW_APP" "$APP"
codesign --verify --deep --strict "$APP"
echo "Actual Control.app staged"

OLD="$HOME/Library/Deskflow"
NEW="$HOME/Library/Actual Control"
if test -d "$NEW"; then
  echo "Actual Control settings already exist, left unchanged: $NEW"
elif test -f "$HOME/Library/Orbit/Orbit.conf"; then
  echo "Actual Control copies Orbit's settings when it starts"
elif test -f "$OLD/Deskflow.conf"; then
  mkdir -p "$NEW/tls"
  sed -e 's|/Library/Deskflow/|/Library/Actual Control/|g' \
      -e 's|tls/deskflow\.pem|tls/actualcontrol.pem|g' \
      -e 's|deskflow-server\.conf|actualcontrol-server.conf|g' \
      -e 's|Logs/deskflow\.log|Logs/actualcontrol.log|g' \
      "$OLD/Deskflow.conf" > "$NEW/Actual Control.conf"
  test -f "$OLD/deskflow-server.conf" && cp -p "$OLD/deskflow-server.conf" "$NEW/actualcontrol-server.conf"
  cp -p "$OLD/tls/deskflow.pem" "$NEW/tls/actualcontrol.pem"
  chmod 600 "$NEW/tls/actualcontrol.pem"
  for f in trusted-clients trusted-servers; do test -e "$OLD/tls/$f" && cp -pR "$OLD/tls/$f" "$NEW/tls/$f"; done
  echo "Settings copied to $NEW; remaining Deskflow references:"
  grep -n -i "deskflow" "$NEW/Actual Control.conf" || echo "  none"
else
  echo "No earlier settings found, starting fresh"
fi
