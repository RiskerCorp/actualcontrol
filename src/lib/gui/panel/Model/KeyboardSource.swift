// SPDX-FileCopyrightText: (C) 2026 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.

/// Whose keyboard and mouse this Mac uses: its own, which it then shares (it is
/// the server), or those of a server on the network
enum KeyboardSource: Equatable, Sendable {
    case thisMac
    case server(address: String, name: String)
}
