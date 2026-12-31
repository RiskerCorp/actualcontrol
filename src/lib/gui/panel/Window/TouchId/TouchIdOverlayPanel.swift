// SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.

import AppKit

/// Holds the Touch ID glyph over the menu bar icon: borderless, above the
/// menu bar, and able to be key, which Touch ID needs, without activating
/// Actual Control (the user keeps typing in the app in front). Clicks go through, to
/// the icon under it.
final class TouchIdOverlayPanel: NSPanel {
    /// \p pill: an opaque capsule under the glyph, to hide another app's icon
    init(center: NSPoint, size: NSSize, pill: Bool) {
        super.init(
            contentRect: NSRect(x: center.x - size.width / 2, y: center.y - size.height / 2, width: size.width, height: size.height),
            styleMask: [.borderless, .nonactivatingPanel],
            backing: .buffered,
            defer: false
        )
        isOpaque = false
        backgroundColor = .clear
        hasShadow = false
        level = .popUpMenu
        hidesOnDeactivate = false
        isReleasedWhenClosed = false
        ignoresMouseEvents = true
        collectionBehavior = [.canJoinAllSpaces, .stationary, .fullScreenAuxiliary, .ignoresCycle]
        if pill {
            contentView = TouchIdPillView()
        }
    }

    override var canBecomeKey: Bool { true }
}
