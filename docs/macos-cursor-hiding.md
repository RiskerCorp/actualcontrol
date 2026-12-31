<!-- SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux -->
<!-- SPDX-License-Identifier: MIT -->
<!-- Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md. -->
<!-- Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md. -->

# macOS server cursor hiding

Upstream's [issue #10225](https://github.com/deskflow/deskflow/issues/10225)
tracks the server cursor remaining visible when crossing an edge containing
the menu bar or Dock. Deskflow 1.27 stopped warping the server cursor back to
the center and instead disconnects physical mouse motion from its position.
This fork inherited that code; its file transfer, clipboard and trackpad
changes did not replace the cursor hiding mechanism.

An already visible menu bar may work normally. Revealing an auto-hidden menu
bar during departure can override the hide asynchronously, especially when
leaving a native fullscreen app. See the investigation in
[PR #10184](https://github.com/deskflow/deskflow/pull/10184). That PR was closed;
it used an undocumented menu-bar notification to reapply hiding.

## Why the cursor kept moving

Disconnecting the mouse from the cursor
(`CGAssociateMouseAndMouseCursorPosition`) only works for the frontmost app.
The server runs in the background: the call reports success and does nothing.
Swallowing the moves in the event tap does not stop the cursor either. It kept
moving on the server, usually unseen, while every way to ask for its position
reported that it stood still. Measured on macOS 27.0.

## Holding the cursor

On departure the cursor goes to the center of the main display, away from the
Dock, the menu bar and the hot corners, and it is put back there after every
move (`OSXCursorHold.h`):

- macOS ignores a jump to where it thinks the cursor already is, so the place
  alternates between two adjacent pixels.
- The jump counts as mouse motion in the delta of the next event. The motion
  for the client is therefore taken from the position, not from the delta.
- A tagged event follows each jump through the same event tap, and never
  reaches an app. Moves before it started from the old place, moves after it
  from the center.

## Hiding the cursor

For the first second after departure the server reasserts hiding every 100 ms,
using a balanced `CGDisplayShowCursor` / `CGDisplayHideCursor` pair.
Apple documents the need to balance requests in
[Controlling the Mouse Cursor](https://developer.apple.com/library/archive/documentation/GraphicsImaging/Conceptual/QuartzDisplayServicesConceptual/Articles/MouseCursor.html).
After that it checks every half second until the cursor is back, and hides it
again if it is reported visible. `CGCursorIsVisible()` is not a reliable check
for this bug, as affected setups can report hidden while showing a cursor, so
hiding is also reasserted every 5 seconds regardless. Not more often: each pair
shows the cursor for about a millisecond.

Retries stop on return, shutdown, or a CoreGraphics failure. They run on the
same event queue as screen transitions; returning quickly cannot leave a
delayed hide running afterwards. Accessibility permission loss posts Quit
so cleanup also runs on that thread. Clients do not run the retries.

## Mission Control

While Mission Control is open the Dock keeps the cursor visible, whatever other
apps hide. Leaving the server therefore closes it. macOS only offers a toggle
for that, and a Dock that slides out at the edge keeps the cursor visible too:
taking that for Mission Control opened it. So the server first looks if the
Dock has its "Mission Control" accessibility group (identifier `mc`), which
exists only while it is open (`OSXMissionControl.mm`). The window of the Dock is
no help: it covers the whole display in both cases. Measured on macOS 27.0; a
Dock that slid out lets go of the cursor within 100 ms after it moved away.

## Manual verification

Use the new build on the Mac server; a client update is not required for this
change. With the client above the server and the menu bar set to hide in
fullscreen:

1. Put a browser in native fullscreen. Cross the top edge both slowly and
   quickly, including after lingering at the top to reveal the menu bar.
   Check the physical server display for a ghost cursor while moving on the
   client, including after waiting more than one second.
2. Repeat on the desktop and with a windowed browser, and through other edges
   (including the Dock edge).
3. Return in less than 100 ms, between retries, and after several seconds.
   The cursor should appear immediately and remain visible on the server.
4. Disconnect or stop the server while controlling the client. The local
   cursor should reappear and track the mouse normally.
5. Repeat with file drags to/from the server and trackpad gestures. Neither
   input capture nor drag handover should change.

Verbose logs include `reapplying cursor hiding` for each retry.
Compilation and automated regression tests do not verify the visual fullscreen
behavior; it requires the two-machine check above.
