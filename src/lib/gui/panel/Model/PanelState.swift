// SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

/// Everything the panel shows, sent by Actual Control whenever it changes
struct PanelState: Equatable, Sendable {
    var mode = CoreMode.none
    var phase = ConnectionPhase.idle
    var statusText = ""
    /// The menu bar icon follows the connection state
    var animatedMenuBarIcon = false
    var server = ServerOptions()
    var client = ClientOptions()
    var servers: [FoundServer] = []
    /// Address of the found server matching `client.host`, if any
    var selectedServer: String?
    /// The other Mac asked to connect to this one, until it does or when it failed
    var connectRequest: ConnectRequest?
    var arrangement = Arrangement()
    /// Nil in a build that has no updates
    var updates: UpdateOptions?

    /// Whose keyboard and mouse this Mac uses; nil before the first choice
    var keyboardSource: KeyboardSource? {
        switch mode {
        case .none: return nil
        case .server: return .thisMac
        case .client:
            if let server = servers.first(where: { $0.address == selectedServer }) {
                return .server(address: server.address, name: server.name)
            }
            // chosen before, but not found on the network right now
            let name = client.host.hasSuffix(".local") ? String(client.host.dropLast(6)) : client.host
            return client.host.isEmpty ? nil : .server(address: client.host, name: name)
        }
    }

    /// The Macs connected to each other now, which another choice would part
    var connectedMacs: [String] {
        switch (mode, keyboardSource) {
        case (.server, _): arrangement.connectedClients.map(\.name)
        case (.client, .server(_, let name)) where phase == .connected: [name]
        default: []
        }
    }
}
