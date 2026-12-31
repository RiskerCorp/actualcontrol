#!/bin/bash
# SPDX-FileCopyrightText: (C) 2026 A. Ichou
# SPDX-License-Identifier: MIT
# Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.
# Have Apple notarize a disk image and attach the result, so that it opens on
# any Mac without a warning, also offline.
# usage: notarize.sh <dmg> <App Store Connect key.p8> <key id> <issuer id>
set -euo pipefail
DMG=$1
KEY=(--key "$2" --key-id "$3" --issuer "$4")

RESULT=$(xcrun notarytool submit "$DMG" "${KEY[@]}" --wait --timeout 30m --output-format json) || true
echo "$RESULT"
field() { plutil -extract "$1" raw -o - - <<< "$RESULT" 2>/dev/null || true; }
if [ "$(field status)" != Accepted ]; then
  echo "error: Apple did not notarize $DMG" >&2
  ID=$(field id)
  if [ -n "$ID" ]; then xcrun notarytool log "$ID" "${KEY[@]}" >&2 || true; fi
  exit 1
fi

xcrun stapler staple "$DMG"
# what a Mac that downloads it checks
spctl --assess --type open --context context:primary-signature --verbose "$DMG"
