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
which stays. Every installed Actual Control then updates itself to it:

```bash
git tag -a v1.4.0 -m "Actual Control 1.4.0"
git push origin v1.4.0
```

It runs on Apple Silicon with macOS 27 or later: the OpenSSL of Homebrew inside
is built for the macOS of the build machine.

## Secrets

Six repository secrets, set once by someone who may sign for the Apple team:

| Secret | What |
| --- | --- |
| `DEVELOPER_ID_P12` | the *Developer ID Application* certificate with its private key, as base64 of a `.p12` |
| `DEVELOPER_ID_P12_PASSWORD` | the password chosen when exporting that `.p12` |
| `NOTARY_KEY_P8` | an App Store Connect team key with the *Developer* role, the whole `.p8` file |
| `NOTARY_KEY_ID` | the ID of that key |
| `NOTARY_ISSUER_ID` | the issuer ID, above the list of keys |
| `SPARKLE_PRIVATE_KEY` | the key that updates are signed with |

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
5. Make the key for updates:

   ```bash
   tools/release/make-update-key.sh
   ```

   It puts the private half in the secret, without showing it, and the public
   half in `tools/release/update-key.pub`. Commit that file: it goes into the app.

When the certificate expires, the workflow stops with an error; dmgs that were
made before keep working. Repeat steps 1, 2 and 4.

## Updates

The app updates itself with [Sparkle](https://sparkle-project.org). Every day it
reads `appcast.xml` of the latest release, which the workflow adds to each
release. It takes a new version only if that is signed with the update key, and
installs it once no one has used the Mac for five minutes and no files are being
copied. A dmg of a run started by hand is not a release, so no one gets it by
itself; who installs it still gets the next release.

A build from source has no key and leaves updates alone. Someone who gives out
builds of their own sets `-DUPDATE_KEY` and `-DUPDATE_FEED`.

If the update key is lost, or someone else may have it: delete
`update-key.pub`, make a new one and release. Installed apps accept the new key
because the dmg is notarized and signed by the same Apple team; don't change that
team in the same release.

## On your own Mac

```bash
python3 -m venv .venv && .venv/bin/pip install --require-hashes -r tools/release/requirements.txt
tools/filedrag/package-macos.sh build dist "<codesign identity>"
PATH="$PWD/.venv/bin:$PATH" tools/release/make-dmg.sh "dist/Actual Control.app" dist "<codesign identity>"
```

The first script empties `dist`. The window of the dmg is described in
`tools/release/dmg/settings.py`; run `swift background.swift` in that folder to
draw its background again.
