// SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit file added: 2026-11-04 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

import Foundation
import Network

/// Takes requests of other computers while listening (see RemoteMessage)
@MainActor
final class RemoteListener {
    var onRequest: (RemoteRequest) -> Void = { _ in }
    /// JPEG, for the computer with that certificate; nil if it is not for that one
    var wallpaper: (_ certificate: Data) async -> Data? = { _ in nil }
    /// It listens now, or it can't
    var onChange: () -> Void = {}

    /// Where it listens, once it does
    private(set) var port: UInt16?
    /// Not listening yet, nor failed
    var isStarting: Bool { listener != nil && port == nil }

    private var listener: NWListener?
    private var wantedPort: UInt16 = 0
    private var certificate = Data()
    /// The connections, by the request they made; nil before it
    private var open: [ObjectIdentifier: (connection: LineConnection, request: RemoteRequest?)] = [:]

    /// One request at a time asks its user something
    fileprivate(set) weak var asking: RemoteRequest?
    /// Wrong codes, of all requests together: a new connection gives no new tries
    private var wrongCodes = 0
    /// No new codes until then, so nobody can go through them all
    private let pause = Delay()

    /// Wrong codes before no code is given for a while
    static let tries = 3
    private static let pauseTime: TimeInterval = 60

    /// Does nothing when it listens there with that certificate already
    func start(port: UInt16, identity: TlsIdentity) {
        guard listener == nil || port != wantedPort || identity.digest != certificate else { return }
        stop()
        wantedPort = port
        certificate = identity.digest
        let parameters = identity.parameters(isServer: true)
        // a connection of before may still be closing on this port
        parameters.allowLocalEndpointReuse = true
        do {
            let listener = try NWListener(using: parameters, on: NWEndpoint.Port(rawValue: port) ?? .any)
            listener.stateUpdateHandler = { [weak self, weak listener] state in
                MainActor.assumeIsolated {
                    guard let self, self.listener === listener else { return }
                    self.changed(to: state)
                }
            }
            listener.newConnectionHandler = { [weak self] connection in
                MainActor.assumeIsolated { self?.take(LineConnection(connection)) }
            }
            self.listener = listener
            listener.start(queue: .main)
        } catch {
            failed("\(error)")
        }
    }

    func stop() {
        listener?.cancel()
        listener = nil
        port = nil
        for (connection, request) in open.values {
            connection.close()
            request?.closed()
        }
        open = [:]
    }

    private func changed(to state: NWListener.State) {
        switch state {
        case .ready:
            port = listener?.port?.rawValue
            Log.info("remote control: listening on port \(wantedPort)")
            onChange()
        case .failed(let error), .waiting(let error):
            failed(error.reason)
        default:
            break
        }
    }

    private func failed(_ reason: String) {
        Log.warning("remote control: cannot listen on port \(wantedPort): \(reason)")
        stop()
        onChange()
    }

    private func take(_ connection: LineConnection) {
        let id = ObjectIdentifier(connection)
        open[id] = (connection, nil)
        connection.onLine = { [weak self, weak connection] line in
            guard let self, let connection else { return }
            if let request = open[id]?.request {
                request.take(RemoteMessage(line: line))
            } else {
                start(RemoteMessage(line: line), from: connection)
            }
        }
        connection.onClose = { [weak self] _ in
            self?.open.removeValue(forKey: id)?.request?.closed()
        }
        connection.start()
        // one request per connection, soon after it opens
        later(RemoteMessage.timeout) { [weak self, weak connection] in
            guard let self, let connection, let entry = open[id], entry.request == nil else { return }
            open[id] = nil
            connection.close()
        }
    }

    private func start(_ message: RemoteMessage, from connection: LineConnection) {
        guard let certificate = connection.otherCertificate,
              [RemoteMessage.connect, RemoteMessage.wallpaper].contains(message.command) else {
            return refuse(connection, "Unknown command")
        }
        if message.command == RemoteMessage.wallpaper {
            return sendWallpaper(to: certificate, over: connection)
        }
        let request = RemoteRequest(
            self, connection, name: message.name ?? "", server: message.server ?? "",
            ownCertificate: self.certificate, certificate: certificate
        )
        open[ObjectIdentifier(connection)]?.request = request
        Log.info("remote control: \(request.name) asks this computer to connect to \(request.server)")
        onRequest(request)
    }

    private func sendWallpaper(to certificate: Data, over connection: LineConnection) {
        Task { [weak self] in
            guard let picture = await self?.wallpaper(certificate) else {
                self?.refuse(connection, "No wallpaper")
                return
            }
            // the other side closes the connection once it has it all
            connection.send(RemoteMessage(picture: picture).line)
        }
    }

    private func refuse(_ connection: LineConnection, _ error: String) {
        open[ObjectIdentifier(connection)] = nil
        connection.finish(with: RemoteMessage(ok: false, error: error).line)
    }
}

/// For the requests
extension RemoteListener {
    /// Whether `request` may ask its user something now
    func letAsk(_ request: RemoteRequest) -> Bool {
        if asking == nil { asking = request }
        return asking === request
    }

    var givesNoCode: Bool { pause.isRunning }

    func codeWasRight() {
        wrongCodes = 0
    }

    /// Returns whether another try is left
    func codeWasWrong() -> Bool {
        wrongCodes += 1
        guard wrongCodes >= Self.tries else { return true }
        wrongCodes = 0
        pause.start(Self.pauseTime) {}
        return false
    }

    func ended(_ request: RemoteRequest, _ connection: LineConnection) {
        if asking === request { asking = nil }
        open[ObjectIdentifier(connection)] = nil
    }
}
