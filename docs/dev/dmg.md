<!-- SPDX-FileCopyrightText: (C) 2026 A. Ichou -->
<!-- SPDX-License-Identifier: MIT -->
<!-- Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md. -->

# The dmg

A merge to `main` does not make a dmg. Start one by hand:

```bash
gh workflow run dmg.yml -R RiskerCorp/actualcontrol --ref main
```

[dmg.yml](../../.github/workflows/dmg.yml) then builds the app, runs the tests,
signs the app, puts it in a disk image and has Apple notarize that. The result,
`ActualControl-<version>.dmg`, is at the bottom of the run under
[Actions](https://github.com/RiskerCorp/actualcontrol/actions/workflows/dmg.yml)
for 90 days. The last number of the version counts the commits since the last
`v*` tag.

A tag `vMAJOR.MINOR.PATCH` makes one too, and gets a
[release](https://github.com/RiskerCorp/actualcontrol/releases) with the dmg,
which stays:

```bash
git tag -a v1.4.0 -m "Actual Control 1.4.0"
git push origin v1.4.0
```

It runs on Apple Silicon with macOS 27 or later: the Homebrew libraries inside
are built for the macOS of the build machine.

The dmg is for your own Macs, also the one in a release while this repository
is private. Once others can download it, the matching source of the libraries has
to come with it: see [releases](../releases.md).

## Secrets

Five repository secrets, set once by someone who may sign for the Apple team:

| Secret | What |
| --- | --- |
| `DEVELOPER_ID_P12` | the *Developer ID Application* certificate with its private key, as base64 of a `.p12` |
| `DEVELOPER_ID_P12_PASSWORD` | the password chosen when exporting that `.p12` |
| `NOTARY_KEY_P8` | an App Store Connect team key with the *Developer* role, the whole `.p8` file |
| `NOTARY_KEY_ID` | the ID of that key |
| `NOTARY_ISSUER_ID` | the issuer ID, above the list of keys |

1. Xcode → Settings → Accounts → the team → Manage Certificates → **+** →
   *Developer ID Application*. Only the Account Holder can do this.
2. Keychain Access → login → My Certificates → right-click *Developer ID
   Application* → Export, as `.p12` with a password.
   This must say *Developer ID Application*, not *Apple Distribution*:

   ```bash
   /usr/bin/openssl pkcs12 -in DeveloperID.p12 -nokeys | grep subject
   ```

3. [App Store Connect](https://appstoreconnect.apple.com/access/integrations/api)
   → Team Keys → **+**, role *Developer*. The `.p8` downloads only once.
4. Store them:

   ```bash
   base64 -i DeveloperID.p12 | gh secret set DEVELOPER_ID_P12 -R RiskerCorp/actualcontrol
   gh secret set DEVELOPER_ID_P12_PASSWORD -R RiskerCorp/actualcontrol
   gh secret set NOTARY_KEY_P8 -R RiskerCorp/actualcontrol < AuthKey_XXXXXXXXXX.p8
   gh secret set NOTARY_KEY_ID -R RiskerCorp/actualcontrol
   gh secret set NOTARY_ISSUER_ID -R RiskerCorp/actualcontrol
   ```

   Then delete the `.p12`: whoever has it can sign as you.

When the certificate expires, the workflow stops with an error; dmgs that were
made before keep working. Repeat steps 1, 2 and 4.

## On your own Mac

```bash
python3 -m venv .venv && .venv/bin/pip install --require-hashes -r tools/release/requirements.txt
tools/filedrag/package-macos.sh --dev build dist "<codesign identity>"
PATH="$PWD/.venv/bin:$PATH" tools/release/make-dmg.sh "dist/Actual Control.app" dist "<codesign identity>"
```

The first script empties `dist`. The window of the dmg is described in
`tools/release/dmg/settings.py`; run `swift background.swift` in that folder to
draw its background again.
