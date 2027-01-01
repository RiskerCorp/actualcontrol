// SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
// SPDX-FileCopyrightText: (C) 2024 - 2026 Chris Rizzitello <sithord48@gmail.com>
// SPDX-FileCopyrightText: (C) 2012 - 2024 Synergy App Ltd
// SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

import ActualControlBridge
import AppKit

/// The menu bar panel
extension AppController {
    func updatePanel() {
        // once: many changes come together
        guard !isPanelUpdatePending else { return }
        isPanelUpdatePending = true
        later { [weak self] in
            guard let self else { return }
            isPanelUpdatePending = false
            panel.update(panelState())
        }
    }

    private func panelState() -> PanelState {
        endModeChanges()
        var state = PanelState()
        state.mode = core.mode
        state.phase = status.phase
        state.statusText = status.text
        state.animatedMenuBarIcon = SettingsFile.bool(.animatedMenuBarIcon)
        state.server = ServerOptions(
            trackpadGestures: SettingsFile.bool(.trackpadGestures),
            fileDragDrop: SettingsFile.bool(.fileDragDrop),
            clipboard: SettingsFile.bool(.clipboard),
            touchIdInMenuBar: SettingsFile.bool(.touchIdInMenuBar)
        )
        state.client = ClientOptions(
            host: serverAddress,
            scrollSpeed: SettingsFile.double(.scrollSpeedVertical),
            screenUnlock: ScreenUnlockPassword.isStored,
            screenUnlockError: screenUnlockError
        )
        // servers to use; a server also lists the clients to ask, but not the
        // computers connected to it already
        let isServer = core.mode == .server
        state.servers = otherComputers
            .filter { isServer ? !connectedClients.contains($0.name) : !$0.isClient }
            .map { computer in
                let addresses = computer.addresses.isEmpty ? "" : " (\(computer.addresses.joined(separator: ", ")))"
                return FoundServer(
                    name: computer.name, address: computer.address, detail: computer.host + addresses,
                    canConnect: computer.controlPort != 0, isClient: computer.isClient,
                    isChanging: isServer && modeChanges[computer.name] != nil
                )
            }
        state.selectedServer = foundServer?.address
        state.connectRequest = connectRequest
        state.updates = updates?.options
        state.arrangement = panelArrangement()
        return state
    }

    private func panelArrangement() -> Arrangement {
        let serverName = SettingsFile.computerName
        let computers = arrangement.places.enumerated().filter { !$1.isEmpty }.map { place, name in
            ArrangedComputer(
                name: name, column: place % arrangement.columns, row: place / arrangement.columns,
                isServer: name == serverName, isConnected: connectedClients.contains(name),
                deadCorners: ServerArrangement.deadCorners(of: name)
            )
        }
        return Arrangement(columns: arrangement.columns, rows: arrangement.rows, computers: computers)
    }

    func perform(_ action: PanelAction) {
        switch action {
        case .useThisMac:
            if core.mode != .server { setMode(.server) }
        case .setOption(let option, let isOn):
            SettingsFile.set(option, isOn)
            updatePanel()
            // only the menu bar icon follows that one
            if option != .animatedMenuBarIcon { core.reload() }
        case .pickServer(let address):
            useServer(address.trimmingCharacters(in: .whitespacesAndNewlines))
        case .connectClient(let address):
            connectClient(address)
        case .answerConnectClient(let code):
            answerConnectRequest(code: code)
        case .cancelConnectClient:
            cancelConnectRequest()
        case .moveComputer(let from, let to):
            guard arrangement.move(from: from, to: to) else { return }
            arrangement.save()
            arrangementChanged()
        case .setDeadCorner(let computer, let corner, let isDead):
            guard arrangement.setDeadCorner(corner, of: computer, isDead) else { return }
            arrangementChanged()
        case .setScrollSpeed(let speed):
            guard speed > 0 else { return }
            SettingsFile.set(.scrollSpeedVertical, speed)
            SettingsFile.set(.scrollSpeedHorizontal, speed)
            updatePanel()
            core.reload()
        case .setScreenUnlockPassword(let password):
            // the client types it into its lock screen after Touch ID on the server
            screenUnlockError = nil
            do {
                try ScreenUnlockPassword.store(password)
            } catch {
                screenUnlockError = error.message
            }
            updatePanel()
        case .removeScreenUnlockPassword:
            ScreenUnlockPassword.remove()
            screenUnlockError = nil
            updatePanel()
        case .setAutomaticUpdates(let isOn):
            updates?.isAutomatic = isOn
        case .updateNow:
            updates?.updateNow()
        case .restart:
            restartCore()
        case .quit:
            NSApplication.shared.terminate(nil)
        }
    }

    /// The server takes it without dropping the clients
    private func arrangementChanged() {
        updatePanel()
        core.reload()
    }

    /// Server: a new computer appears in the arrangement as soon as it connects,
    /// next to the server. The server then accepts it when it tries again.
    func placeClient(_ name: String) {
        guard !SettingsFile.bool(.hasOwnConfigFile), !arrangement.isFull, !arrangement.contains(name) else { return }
        Log.info("placing \(name) next to the server")
        arrangement.add(name, nextTo: SettingsFile.computerName)
        arrangement.save()
        arrangementChanged()
    }
}
