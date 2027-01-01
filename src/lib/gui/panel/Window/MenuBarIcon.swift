// SPDX-FileCopyrightText: (C) 2027 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.

import AppKit

/// The logo in the menu bar. A template: macOS gives it the colour of the
/// other icons there
@MainActor
enum MenuBarIcon {
    private static let side: CGFloat = 18

    static let image: NSImage = {
        let image = NSImage(size: NSSize(width: side, height: side), flipped: true) { _ in
            guard let context = NSGraphicsContext.current?.cgContext else { return false }
            let scale = side / LogoGeometry.size
            context.scaleBy(x: scale, y: scale)
            context.translateBy(x: -LogoGeometry.origin, y: -LogoGeometry.origin)
            context.addPath(LogoGeometry.screen.cgPath)
            context.addPath(LogoGeometry.pointer.cgPath)
            context.fillPath()
            return true
        }
        image.isTemplate = true
        return image
    }()
}
