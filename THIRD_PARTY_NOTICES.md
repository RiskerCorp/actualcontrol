<!-- SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux -->
<!-- SPDX-License-Identifier: MIT -->
<!-- Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md. -->
<!-- Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md. -->

# Third-party notices

Actual Control is a modified version of Orbit and Deskflow. Its combined application code is
distributed under GPL-2.0-only with the OpenSSL linking exception. See `LICENSE`,
`LICENSES/LicenseRef-OpenSSL-Exception.txt` and `NOTICE.md`. There is no warranty.
Original author notices are preserved in the source files.

## Libraries in the app

| Component | License |
| --- | --- |
| OpenSSL 4 | Apache-2.0; linked using the Deskflow OpenSSL exception |
| Sparkle 2 | MIT; it holds bsdiff (BSD-2-Clause), sais-lite (MIT), ed25519 (zlib) and code of Mark Hamlin (BSD-2-Clause) |

Their licenses are in `third-party/`. The app uses no other libraries than these
and those of macOS.

## Images and icons

- Deskflow's mark and wordmark belong to the Deskflow developers and retain
  GPL-2.0-only terms. Displaying them acknowledges the upstream project and
  does not imply endorsement.
- Actual Control's logo is the icon "square-pointer" from Nucleo, resized and
  recoloured. Copyright (c) Nucleo, <https://nucleoapp.com/license>. It is used
  under that license, see `LICENSES/LicenseRef-Nucleo.txt`.
- The optional Buy Me a Coffee button uses the service's official promotional
  button image, obtained from
  <https://cdn.buymeacoffee.com/buttons/v2/default-yellow.png>. The service
  provides promotional buttons through <https://buymeacoffee.com/brand>.
  Its name and artwork remain with their respective owners; no ownership of
  those marks or endorsement is claimed.

## Source access and your rights

The source of a release, with the scripts to build and install it, is the
repository at the tag of that release: <https://github.com/RiskerCorp/actualcontrol>.
You may change and pass on the application under its license; that must keep the
license terms, the notices and the access to the source.
