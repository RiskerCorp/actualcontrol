// SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.

/// Another Mac found on the network with Bonjour: a server, or (in server mode
/// only) any Mac that is not connected to this one
struct FoundServer: Codable, Identifiable, Equatable, Sendable {
    var name: String
    var address: String
    var detail: String
    /// Takes "Connect" from this Mac
    var canConnect = false
    /// Not a server, which shares its own keyboard and mouse
    var isClient = false
    /// Connecting, or switching modes after it left: its button would be
    /// stale, a spinner shows instead
    var isChanging = false

    var id: String { address }
}
