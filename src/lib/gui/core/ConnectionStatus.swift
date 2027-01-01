// SPDX-FileCopyrightText: (C) 2025 - 2026 Deskflow Developers
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

import ActualControlBridge

/// The state of the connection as the panel shows it: a phase and a text
@MainActor
final class ConnectionStatus {
    private(set) var phase = ConnectionPhase.idle
    private(set) var text = "\(AppInfo.name) is not running"
    var onChange: () -> Void = {}

    /// Client: the name of the server, shown once connected
    var serverName = "" {
        didSet {
            if isConnectedAsClient { showConnectedToServer() }
        }
    }

    /// Client: seconds until it tries again
    var retryDelay = -1

    private var isConnectedAsClient = false
    private let countdown = Delay()

    func update(connection: ConnectionState, process: ProcessState, isServer: Bool) {
        countdown.stop()
        isConnectedAsClient = false
        if process != .started || connection == .connected || connection == .disconnected {
            retryDelay = -1
        }

        switch process {
        case .starting: return show(.idle, "is starting...")
        case .retryPending: return show(.idle, "will retry in a moment...")
        case .stopping: return show(.idle, "is stopping...")
        case .stopped: return show(.idle, "is not running")
        case .started: break
        }

        switch connection {
        case .listening:
            if isServer { showClients([]) }
        case .connecting:
            showConnectingToServer()
            if SettingsFile.bool(.countsDownToRetry) {
                countdown.start(1, repeats: true) { [weak self] in self?.showConnectingToServer() }
            }
        case .connected:
            isConnectedAsClient = !isServer
            if !isServer { showConnectedToServer() }
        case .disconnected:
            show(.idle, "is disconnected")
        }
    }

    /// Server: the clients connected to it
    func showClients(_ clients: [String]) {
        if clients.isEmpty {
            show(.waiting, "is waiting for clients")
        } else {
            show(.connected, "is connected to \(clients.joined(separator: ", "))")
        }
    }

    /// Server: a computer is connecting
    func showClientConnecting() {
        show(.connecting, "is connecting...")
    }

    private func showConnectedToServer() {
        show(.connected, "is connected to \(serverName.isEmpty ? SettingsFile.string(.serverAddress) : serverName)")
    }

    private func showConnectingToServer() {
        guard retryDelay >= 2, SettingsFile.bool(.countsDownToRetry) else {
            return show(.connecting, "is connecting...")
        }
        show(.connecting, "is waiting \(retryDelay) seconds before the next retry")
        retryDelay -= 1
    }

    private func show(_ phase: ConnectionPhase, _ what: String) {
        let text = "\(AppInfo.name) \(what)"
        guard phase != self.phase || text != self.text else { return }
        self.phase = phase
        self.text = text
        onChange()
    }
}
