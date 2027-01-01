<!-- SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux -->
<!-- SPDX-License-Identifier: MIT -->
<!-- Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md. -->
<!-- Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md. -->

<p align="center"><img src="docs/images/actualcontrol-icon.png" width="128" alt="Actual Control icon"></p>

<h1 align="center">Actual Control</h1>

<p align="center">
  One keyboard, mouse and trackpad for all your Macs.<br>
  Move the cursor off the edge of one screen, and it goes on at the next Mac.
</p>

<p align="center">
  <a href="https://github.com/RiskerCorp/actualcontrol/releases/latest"><b>Download for Mac</b></a><br>
  <sub>macOS 27 or later, on a Mac with Apple silicon. Free and open source.</sub>
</p>

<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/images/panel-dark.png">
    <img width="380" src="docs/images/panel-light.png" alt="The panel of Actual Control, with two connected Macs">
  </picture>
</p>

## Why

Because Universal Control drives me up the wall. It is a great idea that works
right up to the moment you need it.

- **It hiccups. All the time.** The cursor sticks at the edge, lags behind your
  hand, or does not come across at all.
- **The fix is a joke.** [Apple's advice](https://support.apple.com/en-us/102459)
  when it does not connect: turn it off on every device, restart them all, and
  turn it on again.
- **It is picky.** Every Mac needs the same Apple Account, with Bluetooth, Wi-Fi
  and Handoff on. Good luck with the Mac from work.
- **It stops at three.** One Mac and two others, and that is it.

Actual Control does the same job, without the drama. It needs your network, by
cable or Wi-Fi, and nothing else. The one thing you lose is the iPad.

## What it does

- **Drag and drop**: drag files and folders to the other Mac and drop them
  anywhere, with the progress you know from Finder.
- **Trackpad gestures**: swipe between Spaces, open Mission Control, pinch,
  rotate and scroll smoothly on the other Mac.
- **Clipboard**: copy text or images on one Mac, paste them on the other.
- **Touch ID**: unlock the other Mac with the Touch ID of the one you sit at.
- **Always back**: after sleep, or days apart, your Macs connect again by
  themselves.
- **Private**: everything between your Macs is encrypted and stays on your own
  network. You need no account.

## Install

1. [Download](https://github.com/RiskerCorp/actualcontrol/releases/latest) the
   dmg and drag Actual Control to Applications, on every Mac.
2. Open it. macOS asks for **Accessibility**, to move the cursor and type, and
   for your **local network**, to find your other Macs. Allow both.
3. On the Mac with the keyboard and mouse, click the icon in the menu bar and
   choose **This Mac**. Then click **Connect** next to the other Mac.
4. The first time, the other Mac shows a code of four digits. Type it on the Mac
   you sit at. The other Mac needs no keyboard or mouse for this, only an
   unlocked screen.

New versions install themselves while no one uses the Mac. Turn that off in the
panel, under **?**.

## Coming from Orbit

Actual Control is a fork of Orbit. The first time you open it, it takes over
Orbit's settings and trusted computers. Switch all your Macs at the same time, as
the two do not find each other. macOS asks for the permissions again, and Touch
ID unlock has to be turned on again.

## Build it yourself

You need Xcode, CMake, Ninja and OpenSSL.

```bash
cmake -S . -B build -G Ninja
cmake --build build
```

The app is then in `build/bin`. It does not update itself. More is in
[build.md](docs/dev/build.md), and all settings are in
[Configuration.md](docs/Configuration.md).

Something wrong, or missing? [Open an issue](https://github.com/RiskerCorp/actualcontrol/issues).

## License

GNU General Public License, version 2 only, with the OpenSSL exception
([LICENSE](LICENSE), [LICENSES](LICENSES)). Actual Control is based on
[Orbit](https://github.com/mmmago/orbit) by Lucas Magotteaux and on
[Deskflow](https://github.com/deskflow/deskflow). It is not affiliated with
them, or with Apple. The authors and changes are in [NOTICE.md](NOTICE.md), the
libraries in the [third-party notices](THIRD_PARTY_NOTICES.md).
