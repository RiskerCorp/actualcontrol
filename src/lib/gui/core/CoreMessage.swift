// SPDX-FileCopyrightText: (C) 2025 - 2026 Chris Rizzitello <sithlord48@gmail.com>
// SPDX-FileCopyrightText: (C) 2024 - 2025 Synergy App Ltd
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

import Foundation

/// What the core tells the app, as `command=arguments`
enum CoreMessage: Equatable {
    case connectionState(ConnectionState)
    /// Server: the clients connected to it now
    case connectedClients([String])
    /// Server: a computer that has no place in the arrangement wants to connect
    case unrecognisedClient(String)
    /// Server: a computer opened a connection, it isn't connected yet
    case clientConnecting
    /// Client: seconds until it tries again
    case retryIn(Int)
    /// The certificate of a computer that connects for the first time, and the
    /// name in it if it has one
    case peerFingerprint(hex: String, name: String)
    case missingKeyboardLayouts(String)
    /// Dragged files are on their way to or from another computer
    case copyingFiles(Bool)
    /// The server asks for Touch ID in the menu bar icon to unlock a client
    case touchIdRequest(nonce: String, reason: String)
    case touchIdCancel(nonce: String)

    /// Nil when it is none of these
    init?(command: String, arguments: String) {
        /// The part before the first `separator`, and the rest
        func halves(_ separator: Character) -> (String, String) {
            let parts = arguments.split(separator: separator, maxSplits: 1, omittingEmptySubsequences: false)
            return (String(parts[0]), parts.count > 1 ? String(parts[1]) : "")
        }

        switch command {
        case "connectionState":
            guard let state = ConnectionState(rawValue: arguments) else { return nil }
            self = .connectionState(state)
        case "connectedClients":
            self = .connectedClients(arguments.split(separator: ",").map(String.init))
        case "unrecognisedClient":
            self = .unrecognisedClient(arguments)
        case "clientConnecting":
            self = .clientConnecting
        case "retryIn":
            self = .retryIn(Int(arguments) ?? 0)
        case "peerFingerprint":
            let (hex, name) = halves(" ")
            self = .peerFingerprint(hex: hex.filter { $0 != ":" }, name: name.trimmingCharacters(in: .whitespaces))
        case "missingKeyboardLayouts":
            self = .missingKeyboardLayouts(arguments)
        case "copyingFiles":
            self = .copyingFiles(arguments == "1")
        case "touchIdRequest":
            let (nonce, reason) = halves(":")
            guard !nonce.isEmpty else { return nil }
            self = .touchIdRequest(nonce: nonce, reason: reason)
        case "touchIdCancel":
            self = .touchIdCancel(nonce: arguments)
        default:
            return nil
        }
    }
}
