#!/bin/bash
# SPDX-FileCopyrightText: (C) 2027 A. Ichou
# SPDX-License-Identifier: MIT
# Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.
# Write the file in which installed apps find a new version, signed with the
# private update key, which comes in on standard input.
# usage: make-appcast.sh <dmg> <address of the folder it can be downloaded from> <appcast.xml> <Sparkle's bin folder>
set -euo pipefail
DMG=$1
ADDRESS=$2
APPCAST=$3
TOOLS=$4
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

cp "$DMG" "$WORK/"
"$TOOLS/generate_appcast" --ed-key-file - --download-url-prefix "$ADDRESS/" -o "$WORK/appcast.xml" "$WORK"
# it leaves the signature out when the key is not the one in the app
if ! grep -q 'sparkle:edSignature="' "$WORK/appcast.xml"; then
  echo "error: the private key does not belong to the public key in the app" >&2
  exit 1
fi
mv "$WORK/appcast.xml" "$APPCAST"
