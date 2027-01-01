#!/bin/bash
# SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
# SPDX-License-Identifier: MIT
# Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
# Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
# Sign a built Actual Control.app and zip it.
# usage: package-macos.sh <build-dir> <out-dir> "<codesign identity>"
set -euo pipefail
BUILD=$1
OUT=$2
ID=$3
APP="$OUT/Actual Control.app"
# Apple only notarizes signatures with a secure timestamp
TIMESTAMP=--timestamp=none
if [[ "$ID" == "Developer ID Application"* ]]; then
  TIMESTAMP=--timestamp
fi

rm -rf "$OUT"
cmake --install "$BUILD" --prefix "$OUT" > "$OUT.install.log" 2>&1

# The linker's debug map records the absolute path of every object file, i.e.
# the builder's home directory. Drop it before the binaries are signed below.
for bin in "Actual Control" actualcontrol-core actualcontrol-drag-helper; do
  strip -S "$APP/Contents/MacOS/$bin"
done

for part in /Contents/MacOS/actualcontrol-drag-helper /Contents/MacOS/actualcontrol-core ""; do
  codesign --force --sign "$ID" --options runtime "$TIMESTAMP" "$APP$part"
done
codesign --verify --deep --strict "$APP"

# Only libraries of macOS itself: others are not in the app
for bin in "$APP/Contents/MacOS/"*; do
  if otool -L "$bin" | tail -n +2 | grep -vE "^[[:space:]]+(/usr/lib|/System/Library)/"; then
    echo "error: $bin needs a library that is not part of macOS" >&2
    exit 1
  fi
done

(cd "$OUT" && ditto -c -k --keepParent "Actual Control.app" ActualControl-macos-arm64.zip)
# Keep the historical local installer name, with the release name in checksums.
cp "$OUT/ActualControl-macos-arm64.zip" "$OUT/ActualControl.zip"
(cd "$OUT" && shasum -a 256 ActualControl-macos-arm64.zip > SHA256SUMS)
echo "$OUT/ActualControl.zip"
