// SPDX-FileCopyrightText: (C) 2025 - 2026 Synergy App Ltd
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

import ActualControlBridge
import Foundation

/// The connection of the app to a core that runs, over a local socket
@MainActor
final class CoreConnection {
    enum Event {
        case connected
        /// It runs, but it is of another version than the app
        case otherVersion
        case message(CoreMessage)
        /// It stops, as asked with `stop`
        case stopping
        /// No connection, or it was lost
        case failed
    }

    enum Request {
        case stop
        /// Take the settings again
        case reload
        case touchIdResult(nonce: String, success: Bool)
        /// The menu bar icon is not in sight, so nothing was asked
        case touchIdNotShown(nonce: String)

        fileprivate var line: String {
            switch self {
            case .stop: "stop"
            case .reload: "reload"
            case .touchIdResult(let nonce, let success): "touchIdResult=\(nonce):\(success ? "1" : "0")"
            case .touchIdNotShown(let nonce): "touchIdResult=\(nonce):u"
            }
        }
    }

    var onEvent: (Event) -> Void = { _ in }
    /// It answered
    private(set) var isConnected = false

    private var connection: LineConnection?
    private var triesLeft = 10
    private let retry = Delay()

    func open() {
        triesLeft -= 1
        let connection = LocalSocket.connection(to: AppInfo.coreSocketName)
        connection.onOpen = { [weak connection] in connection?.send(Data("hello=\(AppInfo.exactVersion)".utf8)) }
        connection.onLine = { [weak self] in self?.take(String(decoding: $0, as: UTF8.self)) }
        connection.onClose = { [weak self] in self?.lost($0) }
        self.connection = connection
        connection.start()
    }

    /// No more events after it
    func close() {
        retry.stop()
        connection?.close()
        connection = nil
        isConnected = false
    }

    func send(_ request: Request) {
        guard isConnected else { return Log.warning("no connection to the core for: \(request.line)") }
        connection?.send(Data(request.line.utf8))
    }

    private func lost(_ reason: String) {
        let wasConnected = isConnected
        close()
        if !wasConnected, triesLeft > 0 {
            // it may still be starting
            Log.debug("no connection to the core yet: \(reason)")
            retry.start(0.5) { [weak self] in self?.open() }
        } else {
            Log.warning("no connection to the core: \(reason)")
            onEvent(.failed)
        }
    }

    private func take(_ line: String) {
        Log.debug("from the core: \(line)")
        let parts = line.split(separator: "=", maxSplits: 1, omittingEmptySubsequences: false).map(String.init)
        let arguments = parts.count > 1 ? parts[1] : ""
        switch (parts[0], isConnected) {
        case ("hello", false):
            isConnected = true
            onEvent(.connected)
        case ("versionMismatch", false):
            Log.warning("the core that runs is another version: \(arguments)")
            isConnected = true
            onEvent(.otherVersion)
        case ("error", false):
            Log.error("the core refused the connection: \(arguments)")
            close()
            onEvent(.failed)
        case ("bye", true):
            close()
            onEvent(.stopping)
        case (let command, true):
            if let message = CoreMessage(command: command, arguments: arguments) {
                onEvent(.message(message))
            }
        default:
            break
        }
    }
}
