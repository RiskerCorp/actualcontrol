#!/bin/bash
# SPDX-FileCopyrightText: (C) 2027 A. Ichou
# SPDX-License-Identifier: MIT
# Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.
# Make the key that new versions are signed with. The private half goes straight
# to a secret of the GitHub repository and is not shown or kept here; the public
# half goes to update-key.pub, next to this script: commit that one.
# usage: make-update-key.sh [<owner/repository>]
set -euo pipefail
REPOSITORY=${1:-RiskerCorp/actualcontrol}
PUBLIC="$(cd "$(dirname "$0")" && pwd)/update-key.pub"
if [ -e "$PUBLIC" ]; then
  echo "error: there is a key already. Installed apps only take versions signed with it." >&2
  echo "To replace it all the same, delete $PUBLIC first." >&2
  exit 1
fi

KEYS=$(swift - <<'SWIFT'
import CryptoKit
let key = Curve25519.Signing.PrivateKey()
print(key.rawRepresentation.base64EncodedString(), key.publicKey.rawRepresentation.base64EncodedString())
SWIFT
)
gh secret set SPARKLE_PRIVATE_KEY -R "$REPOSITORY" <<< "${KEYS% *}"
echo "${KEYS#* }" > "$PUBLIC"
echo "Made $PUBLIC"
