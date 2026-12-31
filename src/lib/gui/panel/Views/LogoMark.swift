// SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.

import SwiftUI

/// The Actual Control logo: a pointer (the server, which has the mouse) and
/// the screen it leaves (a client), see LogoGeometry
struct LogoMark: View {
    var pointer: Color
    var screen: Color
    /// How far the pointer is out of the screen: 0 at rest, 1 at its furthest,
    /// just outside the view's frame
    var reach: CGFloat = 0

    var body: some View {
        ZStack {
            LogoPart(path: LogoGeometry.screen)
                .fill(screen)
            LogoPart(path: LogoGeometry.pointer.offsetBy(dx: distance, dy: distance))
                .fill(pointer)
        }
    }

    private var distance: CGFloat { reach * LogoGeometry.travel }
}

/// A part of the logo, scaled to fit the view
private struct LogoPart: Shape {
    let path: Path

    func path(in rect: CGRect) -> Path {
        let scale = min(rect.width, rect.height) / LogoGeometry.size
        let middle = LogoGeometry.origin + LogoGeometry.size / 2
        return path.applying(
            CGAffineTransform(translationX: rect.midX, y: rect.midY)
                .scaledBy(x: scale, y: scale)
                .translatedBy(x: -middle, y: -middle)
        )
    }
}

#Preview {
    LogoMark(pointer: .green, screen: .primary)
        .frame(width: 120, height: 120)
        .padding()
}
