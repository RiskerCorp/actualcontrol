<!-- SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux -->
<!-- SPDX-License-Identifier: MIT -->
<!-- Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md. -->

# Notice

Actual Control is a modified version of **Orbit**
(<https://github.com/mmmago/orbit>), forked from Orbit's `main` branch at
commit `fc5ce1d` (version 1.3.2, November 2026). Orbit is a modified version of
**Deskflow** (<https://github.com/deskflow/deskflow>), forked from Deskflow's
`master` branch at commit `8bbdefd` (October 2026).

- Orbit: Copyright (C) 2026 Lucas Magotteaux
- Deskflow: Copyright (C) 2024-2026 Deskflow Developers
- Synergy: Copyright (C) 2012-2025 Symless Ltd / Synergy App Ltd
- Copyright (C) 2009-2012 Nick Bolton
- Copyright (C) 2002-2009 Chris Schoeneman

Actual Control changes: Copyright (C) 2026 A. Ichou.

Actual Control is distributed under the GNU General Public License, version 2
only, with the OpenSSL exception (see `LICENSE` and `LICENSES/`). Files keep
their original copyright and license headers. Files changed for Orbit or for
Actual Control carry dated change notices; new files identify their author and
license. The full history of changes is in this repository's git log.

"Orbit" and "Deskflow" are the names of the original projects. Actual Control
is not affiliated with or endorsed by them.

## Changes from Deskflow, made in Orbit

October-November 2026, Lucas Magotteaux:

- **Renamed to Orbit**: new name, application id (`io.github.mmmago.orbit`),
  icons and links. The Deskflow update check is removed.
- **macOS only**: the build stops on other platforms.
- **File and folder drag and drop between Macs** (protocol 1.9), with a
  helper process, Finder progress and a copy window.
- **Trackpad gestures forwarded to macOS clients** (protocol 1.10): Dock
  swipes, pinch, rotate, phased trackpad scrolling and the Accessibility Zoom
  gesture, with a setting to turn them off.
- macOS clipboard monitor and cursor-hiding fixes.
- Developer tools for drag and drop and gestures (`tools/`).
- Native SwiftUI menu bar panel and About page.
- Release packaging includes dependency licenses, notices and matching source
  archives, with checks against the shipped library inventory.

## Changes from Orbit

December 2026, A. Ichou:

- **Renamed to Actual Control**: new name, application id
  (`io.github.riskercorp.actualcontrol`), Bonjour service
  (`_actualcontrol._tcp`), file names and links. The settings, certificate and
  trusted computers of an installed Orbit are copied at the first start.
- **Windows and Linux code removed**: the platform backends, the Windows
  daemon, the Windows and Linux installers, and the build options and
  conditional code that referred to them. Two unused job classes and an empty
  test header were removed as well.
- **Unused parts removed**: what was left of the Windows daemon, settings and
  options that only worked on Windows or Linux, code that nothing called, the
  drag and drop and gesture experiments, the Deskflow manual and the dmg
  installer.
- **One cursor on the server**: the cursor really stays in place, and hidden,
  while the mouse controls another Mac (`docs/macos-cursor-hiding.md`).
- **Dead corners and Mission Control**: leaving the server past a Dock that
  slid out no longer opens Mission Control, and a dead corner works on each
  display of the server.
- **Updates with Sparkle**: the updater of Orbit and the unused version check of
  Deskflow are gone. Sparkle installs new versions without a question, while no
  one uses the Mac. The panel has a switch for it, under About.
- **Notarized dmg**: a GitHub workflow builds, tests, signs and notarizes a disk
  image on request or for a version tag (`docs/dev/dmg.md`).
- **Core fixes**: the unlock password is no longer typed once the Mac is
  unlocked, unknown clipboard formats are skipped safely, a delayed switch is
  dropped when its client disconnects, and the 1 MB limit on protocol strings
  is enforced.
- **Input and network fixes**: keyboard broadcasting types on the chosen
  computers again, the switch delay ends when the cursor leaves the bottom
  edge, and the last bytes of a large encrypted message no longer wait for the
  next one.
- **One choice instead of server or client**: the panel asks whose keyboard and
  mouse a Mac uses, and its role follows from that. "Set as client", which
  could swap the server and the client with one click, is gone.
- **Connecting a Mac without a mouse**: "Connect" on the server brings in any
  other Mac, which shows a code of four digits the first time. Every question
  is asked on the server, also when the other Mac is in use or is a server.
- **No crash on quitting**: the list of found Macs no longer reports a change to
  a window that is closing.
- **No Dock icon**: the app stays a menu bar app when it asks a question.
- **Tests**: the server, client, sockets, TLS trust and message framing are
  tested. Tests no longer press real keys or touch the user's settings.
- **Large files split**: code files over 700 lines are divided by topic and
  put in folders. The code itself is unchanged.
- **Threads made safe**: the threads for the network, the events, the keyboard
  and mouse, sleep and dragged files no longer use each other's data unguarded
  or after it is gone. One failed connection no longer stops the server, and a
  computer that does not answer holds up the mouse for two seconds at most.
- **Connections always come back**: after sleep, or days offline, a client and
  its server find each other again by themselves. A server that can't listen
  yet keeps trying, and the app starts an engine that failed or crashed again.
- **Inverted scrolling removed**: scrolling follows the direction of the Mac
  with the mouse.
- **The same scroll speed on every Mac** (protocol 1.14): a mouse wheel scrolls
  the other Mac exactly as far as its own. The scroll speed settings are gone.
- **Without Qt**: the app is in Swift and its engine in C++, with only macOS and
  OpenSSL under it, and Sparkle for updates. The translations of the old windows are gone.
- **New logo**: a mouse pointer that leaves a screen, made from the Nucleo icon
  "square-pointer". It replaces Orbit's rings in the app icon and the menu bar.
  The panel shows it once, at the top.
- **Support button removed**: About no longer has Orbit's Buy Me a Coffee button.
- **No Touch ID in the menu bar**: unlocking the other Mac always asks for Touch
  ID in a small window. The setting to ask in the menu bar icon is gone.
- **No animated menu bar icon**: it no longer moves or turns green with the
  connection. The panel tells the state.
- **Wallpapers in the arrangement**: the panel shows each Mac with its own
  wallpaper. A client sends it, small, only to a server it trusts.

Third-party libraries and artwork retain their respective licenses and
ownership; see `THIRD_PARTY_NOTICES.md` and `third-party/`.
The macOS app includes these documents in `Contents/Resources/Legal/`.
