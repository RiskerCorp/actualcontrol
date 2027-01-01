// SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
// SPDX-FileCopyrightText: (C) 2024 - 2026 Chris Rizzitello <sithord48@gmail.com>
// SPDX-FileCopyrightText: (C) 2012 - 2024 Synergy App Ltd
// SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

import ActualControlBridge
import AppKit

/// Runs the core, finds the other Macs and serves the menu bar panel, which
/// holds the whole interface
@MainActor
final class AppController {
    let core = CoreProcess()
    let status = ConnectionStatus()
    let panel = ActualControlPanelController()
    var arrangement = ServerArrangement()

    // the core
    /// Start the core once the previous one has stopped
    var startsWhenStopped = false
    /// Server: the clients connected to it
    var connectedClients: [String] = []
    /// Server: a computer is connecting, until it is connected or this ends
    let clientConnecting = Delay()
    var isCopyingFiles = false

    /// Nil in a build that has none
    let updates = Updates.isInThisBuild ? Updates() : nil

    // the panel
    var isPanelUpdatePending = false
    /// Why the screen unlock password was not stored
    var screenUnlockError: String?

    // the other Macs
    let advertiser = BonjourAdvertiser()
    let browser = BonjourBrowser()
    /// Every computer takes requests to connect; a server sends them
    let listener = RemoteListener()
    let sender = RemoteSender()
    /// Runs while the listener has no port
    let listenerRetry = Delay()
    /// "Connect" sent to another Mac, as the panel shows it
    var connectRequest: ConnectRequest?
    /// The name of that Mac
    var askedComputer = ""
    /// The request whose code is on this computer's screen
    weak var codeRequest: RemoteRequest?
    /// Computers between two modes, by name: the panel shows a spinner instead of
    /// a button that would be stale ("Connect" on a Mac becoming a server)
    var modeChanges: [String: ModeChange] = [:]

    /// Server: of this Mac and its clients, by name
    var wallpapers: [String: Wallpaper] = [:]
    /// On their way, by the name of the client
    var wallpaperRequests: [String: WallpaperRequest] = [:]

    struct ModeChange {
        var end: Date
        /// Also ends once it advertises as a server
        var untilServer: Bool
    }

    // trust
    /// Certificates the user was asked about already, by the mode this Mac was in:
    /// one refused as a client may still be the server to use
    var checkedCertificates: [CoreMode: Set<String>] = [:]

    static let clientConnectTime: TimeInterval = 30

    init() {
        Log.debug("settings: \(SettingsFile.folder)")
        SettingsFile.set(.lastVersion, AppInfo.shortVersion)

        core.serverConfiguration = { [unowned self] in arrangement.configuration(hotkeys: Hotkeys.lines) }
        core.onStateChange = { [unowned self] in coreStateChanged(to: $0) }
        core.onConnectionChange = { [unowned self] in updateStatus() }
        core.onMessage = { [unowned self] in take($0) }
        core.onStartFailed = { [unowned self] in coreDidNotStart() }

        status.onChange = { [unowned self] in updatePanel() }
        panel.onAction = { [unowned self] in perform($0) }
        panel.onShow = { [unowned self] in updateWallpapers() }
        panel.onCodeCancelled = { [unowned self] in codeRequest?.answer("It was refused there") }

        browser.onChange = { [unowned self] in foundComputersChanged() }
        listener.onRequest = { [unowned self] in take($0) }
        listener.onChange = { [unowned self] in advertise() }
        listener.wallpaper = { [unowned self] in await wallpaper(for: $0) }
        sender.onAsk = { [unowned self] in otherMacAsked($0, server: $1, wrongCodes: $2) }
        sender.onRecognised = { [unowned self] in otherMacRecognised($0) }
        sender.onEnd = { [unowned self] in otherMacAnswered(error: $0) }

        updates?.onChange = { [unowned self] in updatePanel() }
        updates?.whenUnused.isBusy = { [unowned self] in isCopyingFiles }
    }

    func start() {
        panel.installStatusItem()
        checkCertificate()
        setMode(CoreMode(stored: SettingsFile.integer(.coreMode)))
        updates?.start()
    }

    /// Before the app quits
    func end() async {
        startsWhenStopped = false
        panel.hide()
        panel.hideCode()
        advertiser.stop()
        listener.stop()
        sender.cancel()
        await core.end()
    }

    private func checkCertificate() {
        guard SettingsFile.bool(.usesTls) else { return }
        if SettingsFile.integer(.keySize) < TlsIdentity.smallestKey {
            Log.info("the key of the certificate is too small, making a new one")
            SettingsFile.set(.keySize, TlsIdentity.smallestKey)
        }
        if TlsIdentity(path: SettingsFile.string(.certificate))?.keySize != SettingsFile.integer(.keySize) {
            _ = TlsIdentity.create()
        }
    }
}
