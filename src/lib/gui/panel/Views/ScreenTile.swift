// SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

import SwiftUI

/// A computer drawn as a screen. The server's screen has a menu bar, like
/// the main display in the macOS display arrangement.
struct ScreenTile: View {
    let computer: ArrangedComputer
    let isLifted: Bool
    let onCorner: (ScreenCorner) -> Void

    static let cornerRadius: CGFloat = 6

    var body: some View {
        RoundedRectangle(cornerRadius: Self.cornerRadius)
            .fill(color)
            .overlay { wallpaper }
            .overlay(alignment: .top) {
                if computer.isServer {
                    Rectangle()
                        .fill(.white.opacity(0.85))
                        .frame(height: 7)
                }
            }
            .overlay { corners }
            .clipShape(.rect(cornerRadius: Self.cornerRadius))
            .overlay {
                VStack(spacing: 1) {
                    Text(computer.name)
                        .font(.footnote)
                        .bold()
                        .lineLimit(1)
                        .truncationMode(.middle)
                    (computer.isServer ? Text("Server") : Text("Client"))
                        .font(.caption)
                        .opacity(0.8)
                }
                .foregroundStyle(.white)
                .padding(.horizontal, 8)
                .padding(.vertical, 3)
                // readable on any wallpaper
                .background(.black.opacity(computer.wallpaper == nil ? 0 : 0.65), in: .rect(cornerRadius: 7))
                .padding(.horizontal, 6)
                .allowsHitTesting(false)
            }
            .overlay {
                RoundedRectangle(cornerRadius: Self.cornerRadius)
                    .strokeBorder(.black.opacity(0.35), lineWidth: 1)
            }
            .padding(1)
            .shadow(color: .black.opacity(isLifted ? 0.35 : 0), radius: 6, y: 3)
    }

    private var corners: some View {
        ZStack {
            ForEach(ScreenCorner.allCases, id: \.self) { corner in
                ScreenCornerMark(corner: corner, isDead: computer.deadCorners.contains(corner)) { onCorner(corner) }
                    .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: corner.alignment)
            }
        }
    }

    /// Fills the screen, like the wallpaper of the Mac itself
    @ViewBuilder private var wallpaper: some View {
        if let wallpaper = computer.wallpaper {
            Image(decorative: wallpaper.image, scale: 1)
                .resizable()
                .scaledToFill()
                // what sticks out is not part of the screen
                .allowsHitTesting(false)
        }
    }

    /// Without a wallpaper
    private var color: LinearGradient {
        let colors: [Color] = computer.isServer
            ? [Color(red: 0.31, green: 0.55, blue: 0.84), Color(red: 0.12, green: 0.25, blue: 0.48)]
            : [Color(red: 0.43, green: 0.50, blue: 0.58), Color(red: 0.18, green: 0.22, blue: 0.28)]
        return LinearGradient(colors: colors, startPoint: .top, endPoint: .bottom)
    }
}
