// SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
// SPDX-FileCopyrightText: (C) 2024 - 2026 Chris Rizzitello <sithord48@gmail.com>
// SPDX-FileCopyrightText: (C) 2012 - 2024 Synergy App Ltd
// SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

import ActualControlBridge
import CoreGraphics
import Foundation
import SystemConfiguration

/// Server or client, and the other Macs
extension AppController {
    func setMode(_ mode: CoreMode) {
        Log.debug("this Mac is now: \(mode)")
        if core.mode != mode { core.stop() }
        core.mode = mode

        SettingsFile.set(.coreMode, mode.stored)
        if mode == .server, !SettingsFile.bool(.hasOwnConfigFile), arrangement.placeServer(SettingsFile.computerName) {
            arrangement.save()
        }
        if mode != .server { cancelConnectRequest() }

        // the panel lists the servers to use, and on a server the computers to ask
        browser.start()
        updateAdvertising()
        updatePanel()
        if mode != .none { startCore() }
    }

    // MARK: - Being found

    func updateAdvertising() {
        // the other computer trusts the certificate the core uses
        let port = SettingsFile.port
        if port < .max, let identity = TlsIdentity.current() {
            listener.start(port: port + 1, identity: identity)
        } else {
            listener.stop()
        }
        if !listener.isStarting { advertise() }
    }

    /// A server, once it runs, for clients to find it; any other computer always,
    /// for a server to ask it to connect ("Connect" in the server's panel): it may
    /// have no keyboard and mouse to choose anything itself
    func advertise() {
        // another program may have the port, such as Orbit: until it is free, a
        // server can't ask this computer anything
        if listener.port == nil {
            listenerRetry.start(10) { [unowned self] in updateAdvertising() }
        } else {
            listenerRetry.stop()
        }
        let isServer = core.mode == .server
        guard !isServer || core.state == .started else { return advertiser.stop() }
        advertiser.start(.init(
            name: SettingsFile.computerName, port: SettingsFile.port, controlPort: listener.port, isClient: !isServer
        ))
    }

    // MARK: - The server this Mac uses

    /// Empty before the first choice
    var serverAddress: String {
        SettingsFile.string(.serverAddress).trimmingCharacters(in: .whitespacesAndNewlines)
    }

    /// The one found at `serverAddress`
    var foundServer: FoundComputer? {
        otherComputers.first { !$0.isClient && $0.matches(serverAddress) }
    }

    /// The Macs found on the network, except this one
    var otherComputers: [FoundComputer] {
        let ownName = SettingsFile.computerName
        return browser.computers.filter { !$0.name.isSameName(as: ownName) }
    }

    func foundComputersChanged() {
        status.serverName = foundServer?.name ?? ""
        updatePanel()
        updateWallpapers(onlyMissing: true)
    }

    /// Uses the keyboard and mouse of the server at `address`, whatever this
    /// computer did before
    func useServer(_ address: String) {
        guard !address.isEmpty else { return }
        let isOther = address != serverAddress
        if isOther {
            SettingsFile.set(.serverAddress, address)
            foundComputersChanged()
        }
        if core.mode != .client {
            // starts once the server has stopped
            setMode(.client)
        } else if core.state == .stopped || core.state == .retryPending {
            core.start()
        } else if isOther {
            core.restart()
        }
    }

    // MARK: - Asking another Mac to connect to this one, the server

    /// Asks the computer found at `address`
    func connectClient(_ address: String) {
        guard !sender.isBusy, core.mode == .server else { return }
        connectRequest = ConnectRequest(address: address)
        guard let computer = otherComputers.first(where: { $0.address == address }), computer.controlPort != 0 else {
            return otherMacAnswered(error: "It can't be asked to connect right now")
        }
        guard let identity = TlsIdentity.current() else {
            return otherMacAnswered(error: "This Mac has no certificate")
        }
        askedComputer = computer.name
        updatePanel()

        // it connects here by name, so a new address doesn't matter
        let here = FoundComputer(name: "", host: Self.ownHostName, port: SettingsFile.port)
        sender.ask(
            computer.addresses.first ?? computer.host, port: computer.controlPort,
            name: SettingsFile.computerName, server: here.address, identity: identity
        )
    }

    /// The name this computer is reached by on the local network, e.g. my-mac.local
    private static var ownHostName: String {
        // the Bonjour name (System Settings > Sharing), not the BSD host name,
        // which other Macs may not resolve
        if let name = SCDynamicStoreCopyLocalHostName(nil) as String?, !name.isEmpty { return name + ".local" }
        return ProcessInfo.processInfo.hostName
    }

    /// It asks something back, shown in the panel
    func otherMacAsked(_ ask: ConnectRequest.Ask, server: String, wrongCodes: Int) {
        connectRequest?.ask = ask
        connectRequest?.server = server
        connectRequest?.wrongCodes = wrongCodes
        updatePanel()
    }

    /// The user's answer: the code typed, nil to agree
    func answerConnectRequest(code: String?) {
        guard let ask = connectRequest?.ask else { return }
        connectRequest?.ask = nil
        ask == .code ? sender.sendCode(code ?? "") : sender.confirm()
        updatePanel()
    }

    func cancelConnectRequest() {
        guard sender.isBusy else { return }
        sender.cancel()
        connectRequest = nil
        updatePanel()
    }

    func otherMacAnswered(error: String?) {
        defer { updatePanel() }
        if let error {
            connectRequest?.ask = nil
            connectRequest?.error = error
            // goes after a while, unless another try replaced it
            let failed = connectRequest
            later(10) { [weak self] in
                guard let self, connectRequest == failed else { return }
                connectRequest = nil
                updatePanel()
            }
            return
        }
        Log.info("\(askedComputer) connects to this Mac")
        connectRequest = nil
        // a spinner stands in for its button until it is connected
        expectModeChange(of: askedComputer, for: Self.clientConnectTime, untilServer: false)
        showClientConnecting(Self.clientConnectTime)
    }

    /// It proved that it shows the code the user typed: trust it as a client, so
    /// it doesn't have to be accepted
    func otherMacRecognised(_ certificate: Data) {
        let trusted = SettingsFile.trustedClientsFile
        if !TrustedComputers.file(trusted, contains: certificate), !TrustedComputers.file(trusted, add: certificate) {
            Log.warning("could not write \(trusted)")
        }
    }

    // MARK: - A server asks this Mac to connect to it

    func take(_ request: RemoteRequest) {
        request.onRightCode = { [unowned self, unowned request] in
            hideCode(of: request)
            // the user saw this screen: this Mac knows the server from now on
            let trusted = SettingsFile.trustedServersFile
            guard TrustedComputers.file(trusted, add: request.certificate) else {
                Log.error("could not write \(trusted)")
                return request.answer("It could not save the trust")
            }
            settle(request)
        }
        request.onConfirmed = { [unowned self, unowned request] in settle(request) }
        // refused, cancelled on the other Mac, or it took too long
        request.onEnd = { [unowned self, unowned request] in hideCode(of: request) }
        settle(request)
    }

    /// Asks what is still to be settled, or connects
    private func settle(_ request: RemoteRequest) {
        let otherServer = otherServer(than: request)
        let standing = RemoteStanding(
            isTrusted: TrustedComputers.file(SettingsFile.trustedServersFile, contains: request.certificate),
            sharesItsOwn: core.mode == .server,
            usesOtherServer: otherServer != nil,
            confirmed: request.confirmed
        )
        switch standing.nextAsk {
        case .code:
            // nothing of ours shows over the lock screen
            guard !Self.isScreenLocked else { return request.answer("Unlock it first: it has to show a code") }
            if let code = request.askCode() {
                codeRequest = request
                panel.showCode(code, computer: request.name)
            }
        case let ask?:
            request.askToConfirm(ask, server: ask == .leaveServer ? otherServer : nil)
        case nil:
            request.answer()
            Log.info("connecting to \(request.server) as asked by \(request.name)")
            // the answer goes out first
            let server = request.server
            later { [weak self] in self?.useServer(server) }
        }
    }

    private func hideCode(of request: RemoteRequest) {
        guard codeRequest === request else { return }
        codeRequest = nil
        panel.hideCode()
    }

    /// Name of the server this client is connected to, unless it is the one that
    /// sent `request`
    private func otherServer(than request: RemoteRequest) -> String? {
        guard core.mode == .client, status.phase == .connected, !serverAddress.isSameName(as: request.server) else {
            return nil
        }
        guard let server = foundServer else { return serverAddress }
        return server.name.isSameName(as: request.name) ? nil : server.name
    }

    private static var isScreenLocked: Bool {
        let session = CGSessionCopyCurrentDictionary() as? [String: Any]
        return session?["CGSSessionScreenIsLocked"] as? Bool ?? false
    }

    // MARK: - Macs between two modes

    func expectModeChange(of name: String, for seconds: TimeInterval, untilServer: Bool) {
        guard !name.isEmpty else { return }
        modeChanges[name] = ModeChange(end: Date(timeIntervalSinceNow: seconds), untilServer: untilServer)
        // the spinner goes when it is due, if nothing ended it before
        later(seconds + 0.05) { [weak self] in self?.updatePanel() }
        updatePanel()
    }

    /// Forgets those that are over: connected here, advertised as a server when
    /// that ends it, or too long
    func endModeChanges() {
        let servers = browser.computers.filter { !$0.isClient }
        modeChanges = modeChanges.filter { name, change in
            change.end > Date() && !connectedClients.contains(name)
                && !(change.untilServer && servers.contains { $0.name.isSameName(as: name) })
        }
    }
}

extension CoreMode {
    /// As it is in the settings
    var stored: Int {
        switch self {
        case .none: 0
        case .client: 1
        case .server: 2
        }
    }

    init(stored: Int) {
        self = [.client, .server].first { $0.stored == stored } ?? .none
    }
}
