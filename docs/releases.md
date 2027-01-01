<!-- SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux -->
<!-- SPDX-License-Identifier: MIT -->
<!-- Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md. -->
<!-- Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md. -->

# Publishing Actual Control releases

This version of Actual Control has no updater: it never checks for, downloads or
installs a release. Install a new build by replacing `Actual Control.app` yourself.

## Prepare a release

Pushing a tag `vMAJOR.MINOR.PATCH` makes a release with a notarized dmg by
itself: see [dmg.md](dev/dmg.md). Actual Control has its own version sequence,
independent of Deskflow.

Keep the same signing identity, team and bundle identifier
(`io.github.riskercorp.actualcontrol`) across releases: macOS ties its
permissions to them.

The source that goes with a release is this repository at its tag; GitHub puts
it next to the dmg. The app holds no libraries of others but OpenSSL, which the
license leaves out of that source (`LICENSES/LicenseRef-OpenSSL-Exception.txt`).
