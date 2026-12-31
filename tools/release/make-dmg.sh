#!/bin/bash
# SPDX-FileCopyrightText: (C) 2026 A. Ichou
# SPDX-License-Identifier: MIT
# Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.
# Put a signed Actual Control.app in a disk image and sign that too.
# usage: make-dmg.sh <Actual Control.app> <out-dir> "<codesign identity>"
# Needs dmgbuild (pip install -r requirements.txt, next to this script).
set -euo pipefail
APP=$1
OUT=$2
ID=$3
HERE="$(cd "$(dirname "$0")" && pwd)/dmg"
VERSION=$(/usr/libexec/PlistBuddy -c "Print :CFBundleShortVersionString" "$APP/Contents/Info.plist")
DMG="$OUT/ActualControl-$VERSION.dmg"

codesign --verify --deep --strict "$APP"
rm -f "$DMG"
dmgbuild -s "$HERE/settings.py" -D app="$APP" -D here="$HERE" "Actual Control" "$DMG" >&2
codesign --force --sign "$ID" --timestamp "$DMG"

# the app must have come through unchanged: a changed app does not start
MOUNT=$(mktemp -d)
trap 'hdiutil detach -quiet "$MOUNT" || true; rmdir "$MOUNT"' EXIT
hdiutil attach -quiet -nobrowse -readonly -mountpoint "$MOUNT" "$DMG"
codesign --verify --deep --strict "$MOUNT/Actual Control.app"
echo "$DMG"
