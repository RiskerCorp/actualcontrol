// SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit file added: 2026-11-04 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.

/// "Connect" sent to another Mac: waiting for its answer, what it asks back, or
/// why it failed. Everything is answered here, as the other Mac often has no
/// keyboard and mouse of its own.
struct ConnectRequest: Codable, Equatable, Sendable {
    enum Ask: String, Codable, Sendable {
        /// The code on its screen
        case code
        /// Whether it may leave the Mac whose keyboard and mouse it uses now
        case leaveServer
        /// Whether it may stop sharing its own keyboard and mouse
        case stopSharing
    }

    var address: String
    var error: String?
    var ask: Ask?
    /// With `leaveServer`: the Mac it uses now
    var server: String?
    /// With `code`: how many were wrong so far
    var wrongCodes: Int?

    /// Sent, and not failed
    var isOpen: Bool { error == nil }
}
