// SPDX-FileCopyrightText: (C) 2027 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.

import Foundation
import Network

/// Sockets other programs on this Mac find by name, in the user's own folder for
/// temporary files
enum LocalSocket {
    static func path(_ name: String) -> String {
        // as the core finds it: see ipc/LocalSocket.h
        let folder = ProcessInfo.processInfo.environment["TMPDIR"] ?? "/tmp"
        return (folder as NSString).appendingPathComponent(name)
    }

    @MainActor
    static func connection(to name: String) -> LineConnection {
        LineConnection(to: .unix(path: path(name)), using: .tcp)
    }
}
