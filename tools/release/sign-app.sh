#!/bin/bash
# SPDX-FileCopyrightText: (C) 2027 A. Ichou
# SPDX-License-Identifier: MIT
# Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.
# Sign an installed Actual Control.app with everything in it, from the inside out.
# usage: sign-app.sh <Actual Control.app> "<codesign identity, or - for none>"
set -euo pipefail
APP=$1
ID=$2
OPTIONS=(--force --sign "$ID")
# Without an identity the hardened runtime would refuse to load Sparkle
if [ "$ID" != - ]; then OPTIONS+=(--options runtime); fi
# Apple only notarizes signatures with a secure timestamp
if [[ "$ID" == "Developer ID Application"* ]]; then
  OPTIONS+=(--timestamp)
else
  OPTIONS+=(--timestamp=none)
fi

SPARKLE=/Contents/Frameworks/Sparkle.framework
for part in /Contents/MacOS/actualcontrol-drag-helper /Contents/MacOS/actualcontrol-core \
  $SPARKLE/Versions/B/Autoupdate $SPARKLE/Versions/B/Updater.app $SPARKLE ""; do
  codesign "${OPTIONS[@]}" "$APP$part"
done
codesign --verify --deep --strict "$APP"
