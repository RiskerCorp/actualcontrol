# SPDX-FileCopyrightText: (C) 2026 A. Ichou
# SPDX-License-Identifier: MIT
# Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.
"""What the disk image looks like when it opens (read by dmgbuild)."""

import os

app = defines["app"]  # noqa: F821 (dmgbuild provides it)
here = defines["here"]  # noqa: F821
name = os.path.basename(app)

format = "ULMO"
filesystem = "HFS+"
files = [app]
symlinks = {"Applications": "/Applications"}
icon = os.path.join(app, "Contents/Resources/ActualControl.icns")

# drawn by background.swift; background@2x.png is for Retina displays
background = os.path.join(here, "background.png")
# the title bar takes 32 of the height
window_rect = ((200, 200), (680, 440))
default_view = "icon-view"
show_status_bar = False
show_tab_view = False
show_toolbar = False
show_pathbar = False
show_sidebar = False
arrange_by = None
icon_size = 112
text_size = 13
icon_locations = {
    name: (183, 184),
    "Applications": (497, 184),
    # Finder may show hidden files (Command-Shift-.): keep them below the window
    ".background.tiff": (183, 1000),
    ".VolumeIcon.icns": (497, 1000),
    ".fseventsd": (183, 1200),
    ".Trashes": (497, 1200),
}
