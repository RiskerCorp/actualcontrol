// SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

import Foundation
import Observation
import SwiftUI

/// The panel's state and the actions it sends back to Actual Control
@MainActor
@Observable
final class PanelModel {
    private(set) var state = PanelState()

    @ObservationIgnored var send: (PanelAction) -> Void = { _ in }

    /// The About page is shown instead of the settings; the panel opens on
    /// the settings again
    var isShowingAbout = false

    /// The panel's height at most, set from its screen; its content scrolls
    /// above it
    var maxHeight: CGFloat = 10_000

    /// Replaces the state
    func apply(_ new: PanelState) {
        guard new != state else { return }
        if new.keyboardSource != state.keyboardSource || new.connectedMacs.isEmpty {
            pendingSource = nil // the question is about what was there before
        }
        state = new
    }

    /// Chosen while Macs are connected, waiting for the user to confirm: the
    /// mouse used for the click may stop working here
    private(set) var pendingSource: KeyboardSource?

    /// A click on a Mac in the list: at once, or after a question when it would
    /// part Macs that are connected
    func choose(_ source: KeyboardSource) {
        pendingSource = nil
        if source == state.keyboardSource {
            // a click on the one in use tries again when it is not connected
            if case .server(let address, _) = source, state.phase == .idle {
                send(.pickServer(address: address))
            }
        } else if state.connectedMacs.isEmpty {
            use(source)
        } else {
            pendingSource = source
        }
    }

    func confirmPendingSource() {
        guard let source = pendingSource else { return }
        pendingSource = nil
        use(source)
    }

    func dropPendingSource() {
        pendingSource = nil
    }

    private func use(_ source: KeyboardSource) {
        switch source {
        case .thisMac:
            state.mode = .server
            send(.useThisMac)
        case .server(let address, _):
            state.mode = .client
            state.selectedServer = address
            state.phase = .connecting
            send(.pickServer(address: address))
        }
    }

    /// A switch bound to a server or client option; Actual Control applies and saves it
    func option(_ option: Setting, _ path: WritableKeyPath<PanelState, Bool>) -> Binding<Bool> {
        Binding(
            get: { self.state[keyPath: path] },
            set: { value in
                self.state[keyPath: path] = value
                self.send(.setOption(option, value))
            }
        )
    }

    /// Asks the Mac found at `address` to connect to this one, the server
    func connectClient(_ address: String) {
        guard state.connectRequest?.isOpen != true else { return }
        state.connectRequest = ConnectRequest(address: address)
        send(.connectClient(address: address))
    }

    /// Answers what the other Mac asked back: the code typed, or a yes
    func answerConnectClient(code: String? = nil) {
        guard let address = state.connectRequest?.address else { return }
        state.connectRequest = ConnectRequest(address: address)
        send(.answerConnectClient(code: code))
    }

    func cancelConnectClient() {
        state.connectRequest = nil
        send(.cancelConnectClient)
    }

    func moveComputer(from: GridCell, to: GridCell) {
        guard from != to else { return }
        send(.moveComputer(from: from, to: to))
    }

    /// Keeps the cursor on `computer` in that corner, or lets it cross there again
    func toggleDeadCorner(_ corner: ScreenCorner, of computer: ArrangedComputer.ID) {
        guard let index = state.arrangement.computers.firstIndex(where: { $0.id == computer }) else { return }
        let isDead = !state.arrangement.computers[index].deadCorners.contains(corner)
        if isDead {
            state.arrangement.computers[index].deadCorners.insert(corner)
        } else {
            state.arrangement.computers[index].deadCorners.remove(corner)
        }
        send(.setDeadCorner(computer: computer, corner, isDead))
    }

    func setScrollSpeed(_ speed: Double) {
        guard speed != state.client.scrollSpeed else { return }
        state.client.scrollSpeed = speed
        send(.setScrollSpeed(speed))
    }

    /// Stores this Mac's password, checked first, for the server's Touch ID
    func setScreenUnlockPassword(_ password: String) {
        send(.setScreenUnlockPassword(password))
    }

    func removeScreenUnlockPassword() {
        state.client.screenUnlock = false
        send(.removeScreenUnlockPassword)
    }

    func setAutomaticUpdates(_ isOn: Bool) {
        state.updates?.isAutomatic = isOn
        send(.setAutomaticUpdates(isOn))
    }

    func updateNow() {
        send(.updateNow)
    }

    func restart() {
        send(.restart)
    }

    func quit() {
        send(.quit)
    }
}
