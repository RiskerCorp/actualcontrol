<!-- SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux -->
<!-- SPDX-License-Identifier: MIT -->
<!-- Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md. -->
<!-- Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md. -->

# Installing Actual Control on a Mac

1. Package: `tools/filedrag/package-macos.sh build ../dist-actualcontrol "<codesign identity>"`
   (this empties `../dist-actualcontrol` first).
2. `install-actualcontrol.sh <ActualControl.zip> <sha256 of Actual Control.app/Contents/MacOS/actualcontrol-core>`
   puts Actual Control.app in /Applications. The first time, Actual Control
   takes over the settings and certificates of Orbit when it starts. Without
   Orbit, the script copies those of Deskflow, if there are any.
   Quit Actual Control first when updating it.
3. `switch-to-actualcontrol.sh` (once, when replacing Orbit or Deskflow): quits
   the old app, moves it to ~/ActualControl-backups and starts Actual Control.
4. `update-actualcontrol.sh <ActualControl.zip> <sha256>`: quit Actual Control,
   install a new build, start it again.
