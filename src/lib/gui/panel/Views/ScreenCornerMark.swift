// SPDX-FileCopyrightText: (C) 2026 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.

import SwiftUI

/// A corner of a screen in the arrangement: a click keeps the cursor from
/// crossing there, or lets it cross again
struct ScreenCornerMark: View {
    let corner: ScreenCorner
    let isDead: Bool
    let onToggle: () -> Void

    @State private var isHovered = false

    /// The mark is small, the place to click is not
    static let clickSize = CGSize(width: 34, height: 28)
    private static let size: CGFloat = 14

    var body: some View {
        UnevenRoundedRectangle(cornerRadii: radii)
            .fill(isDead ? AnyShapeStyle(.orange) : AnyShapeStyle(.white.opacity(isHovered ? 0.6 : 0.3)))
            .overlay {
                // also there on a light wallpaper
                UnevenRoundedRectangle(cornerRadii: radii)
                    .strokeBorder(.black.opacity(0.25), lineWidth: 1)
            }
            .frame(width: Self.size, height: Self.size)
            .frame(width: Self.clickSize.width, height: Self.clickSize.height, alignment: corner.alignment)
            .contentShape(.rect)
            .onHover { isHovered = $0 }
            .onTapGesture(perform: onToggle)
            .help(isDead ? "The cursor stays here. Click to let it cross." : "Click to keep the cursor from crossing here")
    }

    /// A quarter of a disc: round towards the middle of the screen, and as round
    /// as the screen itself in its corner
    private var radii: RectangleCornerRadii {
        let inner = Self.size
        let outer = ScreenTile.cornerRadius
        return switch corner {
        case .topLeft: .init(topLeading: outer, bottomTrailing: inner)
        case .topRight: .init(bottomLeading: inner, topTrailing: outer)
        case .bottomLeft: .init(bottomLeading: outer, topTrailing: inner)
        case .bottomRight: .init(topLeading: inner, bottomTrailing: outer)
        }
    }
}

extension ScreenCorner {
    var alignment: Alignment {
        switch self {
        case .topLeft: .topLeading
        case .topRight: .topTrailing
        case .bottomLeft: .bottomLeading
        case .bottomRight: .bottomTrailing
        }
    }

    var title: String {
        switch self {
        case .topLeft: "top left"
        case .topRight: "top right"
        case .bottomLeft: "bottom left"
        case .bottomRight: "bottom right"
        }
    }
}
