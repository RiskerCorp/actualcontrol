// SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

/// A computer placed in the server's grid
struct ArrangedComputer: Identifiable, Equatable, Sendable {
    var name: String
    var column: Int
    var row: Int
    var isServer: Bool
    var isConnected: Bool
    /// The cursor stays on this computer there, instead of crossing to another
    var deadCorners: Set<ScreenCorner> = []
    /// Nil when there is none to show: a plain colour then
    var wallpaper: Wallpaper?

    var id: String { name }
    var cell: GridCell { GridCell(column: column, row: row) }

    /// The arrangement shows the server and the clients connected to it
    var isShown: Bool { isServer || isConnected }
}
