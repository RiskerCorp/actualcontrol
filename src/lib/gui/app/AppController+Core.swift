// SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
// SPDX-FileCopyrightText: (C) 2024 - 2026 Chris Rizzitello <sithord48@gmail.com>
// SPDX-FileCopyrightText: (C) 2012 - 2024 Synergy App Ltd
// SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

import ActualControlBridge
import Foundation

/// Starting, stopping and following the core
extension AppController {
    func coreDidNotStart() {
        var text = """
        The Core executable could not be started.
        Please check if you have sufficient permissions to run \(AppInfo.coreName).
        """
        if core.mode == .server {
            let access = SettingsFile.bool(.hasOwnConfigFile) ? "read" : "read and write"
            text += "\nAdditionally, check you are able to \(access) the server config file: \(SettingsFile.serverConfigFile)"
        }
        show(Alert(title: AppInfo.name, text: text))
    }

    func take(_ message: CoreMessage) {
        switch message {
        case .connectionState: break // `CoreProcess` keeps it
        case .connectedClients(let clients): clientsChanged(to: clients)
        case .unrecognisedClient(let name): placeClient(name)
        // it tries again every few seconds while it can't connect
        case .clientConnecting: showClientConnecting(5)
        case .retryIn(let seconds): status.retryDelay = seconds
        case .peerFingerprint(let hex, let name): Task { await checkCertificate(hex, of: name) }
        case .missingKeyboardLayouts(let layouts): Task { await tellMissing(layouts) }
        case .copyingFiles(let isCopying): isCopyingFiles = isCopying
        case .touchIdRequest(let nonce, let reason): panel.beginTouchId(nonce, reason: reason)
        case .touchIdCancel(let nonce): panel.cancelTouchId(nonce)
        }
    }

    private func tellMissing(_ layouts: String) async {
        guard !SettingsFile.bool(.ignoresMissingKeyboardLayouts) else { return }
        let answer = await Alert(
            title: "Missing Keyboard Layouts",
            text: """
            Keyboard layout support requires matching layouts on all computers. \
            The following layouts from the other computer are not installed on this computer:

            \(layouts)

            Please install them to enable support for these layouts.
            """,
            checkbox: "Don't show this again"
        ).ask()
        if answer.isChecked { SettingsFile.set(.ignoresMissingKeyboardLayouts, true) }
    }

    func updateStatus() {
        status.update(connection: core.connectionState, process: core.state, isServer: core.mode == .server)
        if isServing, clientConnecting.isRunning { status.showClientConnecting() }
    }

    func coreStateChanged(to state: ProcessState) {
        // the app quits: don't advertise or start again
        guard !core.isEnding else { return }
        updateStatus()
        updateAdvertising()
        // one that stops doesn't say that its clients are gone
        if state == .stopped || state == .retryPending {
            clientsChanged(to: [])
            isCopyingFiles = false
        }
        updatePanel()
        if state == .stopped { startIfWanted() }
    }

    private var isServing: Bool { core.mode == .server && core.state == .started }

    private func clientsChanged(to clients: [String]) {
        // one more client: the one that was connecting is connected
        if clients.count > connectedClients.count { clientConnecting.stop() }
        // a client that left may be becoming a server: its Bonjour entry still
        // says client for a moment
        for name in connectedClients where !clients.contains(name) {
            expectModeChange(of: name, for: 10, untilServer: true)
        }
        connectedClients = clients
        updatePanel()
        guard isServing else { return }
        if clientConnecting.isRunning {
            status.showClientConnecting()
        } else {
            status.showClients(clients)
        }
    }

    /// Server: shows that a computer is connecting, for at least that long
    func showClientConnecting(_ seconds: TimeInterval) {
        guard isServing else { return }
        if clientConnecting.remaining < seconds {
            clientConnecting.start(seconds) { [unowned self] in
                if isServing { status.showClients(connectedClients) }
            }
        }
        status.showClientConnecting()
    }

    /// There is no start button: the server starts when its mode is chosen, a
    /// client as soon as it has a server
    func startCore() {
        startsWhenStopped = true
        later { [weak self] in self?.startIfWanted() }
    }

    private func startIfWanted() {
        guard startsWhenStopped else { return }
        let canRun = core.mode == .server || (core.mode == .client && !serverAddress.isEmpty)
        // only wait while the previous one stops
        if !canRun || core.state != .stopping { startsWhenStopped = false }
        if canRun, core.state == .stopped { core.start() }
    }

    func restartCore() {
        core.state == .stopped ? core.start() : core.restart()
    }

    /// While the app goes on
    func show(_ alert: Alert) {
        Task { await alert.ask() }
    }
}
