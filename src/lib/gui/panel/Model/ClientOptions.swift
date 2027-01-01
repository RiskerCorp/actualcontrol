// SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.

/// Options that apply when this Mac is a client
struct ClientOptions: Codable, Equatable, Sendable {
    /// The server address this client connects to (host name or IP)
    var host = ""
    /// How far this Mac scrolls with the server's mouse or trackpad; 1 is as far
    var scrollSpeed = 1.0
    /// This Mac's password is stored: the server's Touch ID unlocks it
    var screenUnlock = false
    /// Why the password was not stored
    var screenUnlockError: String?
}
