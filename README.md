<!-- SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux -->
<!-- SPDX-License-Identifier: MIT -->
<!-- Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md. -->
<!-- Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md. -->

<p align="center"><img src="docs/images/actualcontrol-icon.png" width="128" alt="Actual Control icon"></p>

# Actual Control

One keyboard, mouse and trackpad for several Macs, with drag and drop of
files between them, like Universal Control. macOS only.

## Features

- **Drag and drop**: drag files and folders from one Mac to the other and
  drop them anywhere. They show up at once with a Finder-style progress, and
  several transfers can run together.
- **Trackpad gestures**: swipes (Spaces, Mission Control), pinch, rotate,
  smooth scrolling and swiping between pages work on the other Mac, as does
  the Accessibility Zoom gesture.
- **Clipboard**: copy text, HTML or images on one Mac, paste on the other.
- **Touch ID unlock**: unlock a locked client with Touch ID on the server.
- **One cursor**: the cursor only shows on the Mac you are using.
- **Encrypted**: everything goes over one TLS connection on your network.

## Install

There is no public download yet. When there is one, it will be under
[Releases](https://github.com/RiskerCorp/actualcontrol/releases): put
`Actual Control.app` in Applications on every Mac. macOS asks for
**Accessibility** permission; if it blocks the first launch, allow it in System
Settings → Privacy & Security. Every merge to `main` also makes a notarized
[dmg](docs/dev/dmg.md).

On the Mac with the keyboard and mouse, open the panel (menu bar icon), choose
**This Mac**, and click **Connect** next to the other Mac. The first time, that
Mac shows a code of four digits: type it in the panel. The other Mac needs no
keyboard or mouse for this, only an unlocked screen.

Actual Control does not check for updates or install them.

## Settings

The options are in the Actual Control panel (menu bar icon): trackpad gestures,
drag and drop and clipboard on the server, Touch ID unlock on the client. They
are saved in `~/Library/Actual Control/Actual Control.conf`.

## Coming from Orbit

Actual Control used to be called Orbit. It copies Orbit's settings,
certificate and trusted computers the first time it starts.

- Switch all your Macs at the same time: the two do not find each other on the
  network.
- macOS asks for the Accessibility permission again.
- Touch ID unlock has to be turned on again with the password of the Mac.

## License

GNU General Public License, version 2 only, with the OpenSSL exception
([LICENSE](LICENSE), [LICENSES](LICENSES)). Actual Control is based on Orbit and
[Deskflow](https://github.com/deskflow/deskflow) and is not affiliated with
them, or with Apple; the authors and changes are in [NOTICE.md](NOTICE.md).
Each release includes `ActualControl-sources-macos-arm64.tar.gz` with the
matching source of Actual Control and its bundled libraries
([source distribution](docs/source-distribution.md),
[third-party notices](THIRD_PARTY_NOTICES.md)).
