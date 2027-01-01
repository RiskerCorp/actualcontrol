// SPDX-FileCopyrightText: (C) 2027 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.

import ActualControlBridge
import Foundation
import Network

/// Sees to it that the app runs once: a second start shows the panel of the first
@MainActor
final class OnlyInstance {
    /// The app was started again
    var onSecondStart: () -> Void = {}

    private var listener: NWListener?
    private static let socketName = "\(AppInfo.identifier)-gui"

    /// Returns false when the app runs already, which then knows of this start
    func claim() async -> Bool {
        guard await !Self.reachOther() else { return false }
        // no one answers: a socket that is there is left from a crash
        let path = LocalSocket.path(Self.socketName)
        try? FileManager.default.removeItem(atPath: path)
        let parameters = NWParameters.tcp
        parameters.requiredLocalEndpoint = .unix(path: path)
        do {
            let listener = try NWListener(using: parameters)
            listener.newConnectionHandler = { [weak self] connection in
                connection.cancel()
                MainActor.assumeIsolated { self?.onSecondStart() }
            }
            listener.stateUpdateHandler = { state in
                if case .failed(let error) = state { Log.warning("a second start will not be noticed: \(error.reason)") }
            }
            listener.start(queue: .main)
            self.listener = listener
        } catch {
            Log.warning("a second start will not be noticed: \(error)")
        }
        return true
    }

    private static func reachOther() async -> Bool {
        let connection = LocalSocket.connection(to: socketName)
        defer { connection.close() }
        return await withCheckedContinuation { continuation in
            connection.onOpen = { [weak connection] in
                connection?.onClose = { _ in }
                continuation.resume(returning: true)
            }
            connection.onClose = { _ in continuation.resume(returning: false) }
            connection.start()
        }
    }
}
