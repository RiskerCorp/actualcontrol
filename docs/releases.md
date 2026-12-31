<!-- SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux -->
<!-- SPDX-License-Identifier: MIT -->
<!-- Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md. -->
<!-- Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md. -->

# Publishing Actual Control releases

This version of Actual Control has no updater: it never checks for, downloads or
installs a release. Install a new build by replacing `Actual Control.app` yourself.

## Prepare a release

Pushing a `v*` tag makes a release with a notarized dmg by itself
([dmg.md](dev/dmg.md)). That dmg comes without the source archive below, so it
is enough only while the repository is private. For a public release:

1. Tag the release `vMAJOR.MINOR.PATCH`. Actual Control has its own version sequence,
   independent of Deskflow.
2. Build from that tag. Confirm `Actual Control.app/Contents/Info.plist` has the same
   `CFBundleShortVersionString` as the tag (a trailing `.0` is equivalent).
   CMake derives the version from `v*` tags; reconfigure after tagging.
3. Package a self-contained, signed `Actual Control.app` using
   `tools/filedrag/package-macos.sh build dist "<identity>" /path/to/source-cache`.
   Capture the dependency source/notice inventory first as described in
   [source-distribution.md](source-distribution.md). Commit and tag the exact
   source before packaging. The packager verifies the dependency inventory,
   installs legal documents before signing, and emits both the app ZIP and
   `ActualControl-sources-macos-arm64.tar.gz`. Keep the same signing identity/team
   and bundle identifier (`io.github.riskercorp.actualcontrol`) across releases.
   For public distribution, use Developer ID signing and notarization.
4. Upload a ZIP containing `Actual Control.app` at its root as a **release asset**:
   - `ActualControl-macos-arm64.zip` for Apple Silicon;
   - `ActualControl-macos-x86_64.zip` for Intel;
   - `ActualControl-macos-universal.zip` for a universal build.
5. Upload `ActualControl-sources-macos-arm64.tar.gz` and `SHA256SUMS` alongside the app.
   This archive includes the matching Actual Control source and all bundled libraries'
   source, patches, resources and build recipes; GitHub's generated source ZIP
   alone is insufficient for the bundled dependencies. Verify the source asset
   checksum against `Contents/Resources/Legal/SOURCE_CODE.md`. Keep source
   available alongside every distributed binary. Make the source repository
   and both downloads accessible to intended public recipients when publishing.
6. Publish the release.
