<!-- SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux -->
<!-- SPDX-License-Identifier: MIT -->
<!-- Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md. -->
<!-- Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md. -->

# Publishing Actual Control releases

A release goes to everyone: installed apps update themselves to it, unless the
user turned that off in the panel, under About (see [dmg.md](dev/dmg.md#updates)).
Versions up to 1.4.0 have no updater: replace `Actual Control.app` yourself once.

## Prepare a release

Pushing a tag `vMAJOR.MINOR.PATCH` makes a release with a notarized dmg by
itself: see [dmg.md](dev/dmg.md). Actual Control has its own version sequence,
independent of Deskflow.

Keep the same signing identity, team and bundle identifier
(`io.github.riskercorp.actualcontrol`) across releases: macOS ties its
permissions to them.

The source that goes with a release is this repository at its tag; GitHub puts
it next to the dmg. The app holds two libraries of others: OpenSSL, which the
license leaves out of that source (`LICENSES/LicenseRef-OpenSSL-Exception.txt`),
and Sparkle, as its makers built it (`cmake/Sparkle.cmake`).
