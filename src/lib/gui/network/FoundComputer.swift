// SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

import Foundation

/// A computer with Actual Control, found on the network with Bonjour
struct FoundComputer: Equatable, Sendable {
    /// The computer name, which is the name of its Bonjour service
    var name: String
    /// Host name, e.g. my-mac.local
    var host = ""
    /// Where its server listens
    var port: UInt16 = 0
    /// IPv4 addresses of the host
    var addresses: [String] = []
    /// Where it takes requests from other computers, 0 if it doesn't
    var controlPort: UInt16 = 0
    /// Not in server mode: not a server to connect to
    var isClient = false

    static let defaultPort: UInt16 = 24800

    /// What a client connects to: the host, with the port if not the default
    var address: String {
        port == 0 || port == Self.defaultPort ? host : "\(host):\(port)"
    }

    /// Whether `address` (a host name or IP, optionally with :port) is this computer
    func matches(_ address: String) -> Bool {
        var wanted = address.trimmingCharacters(in: .whitespaces)
        // without the port, but an IPv6 address has more colons
        let parts = wanted.split(separator: ":", omittingEmptySubsequences: false)
        if parts.count == 2 { wanted = String(parts[0]) }
        guard !wanted.isEmpty else { return false }
        return [host, name, name + ".local"].contains { $0.isSameName(as: wanted) } || addresses.contains(wanted)
    }
}

extension String {
    /// Computer names differ in more than upper and lower case
    func isSameName(as other: String) -> Bool {
        caseInsensitiveCompare(other) == .orderedSame
    }
}
