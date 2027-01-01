// SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit file added: 2026-11-04 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

import ActualControlBridge
import Foundation
import Network

/// Asks another computer to connect to this one, a server (see RemoteMessage)
@MainActor
final class RemoteSender {
    /// The other computer asks something back, to answer with `sendCode(_:)` or
    /// `confirm()`; `server`: the one it uses now, `wrongCodes`: so far
    var onAsk: (_ ask: ConnectRequest.Ask, _ server: String, _ wrongCodes: Int) -> Void = { _, _, _ in }
    /// It is the one that shows the code the user typed: the SHA-256 of its certificate
    var onRecognised: (Data) -> Void = { _ in }
    /// It connects, or `error`; not called after `cancel()`
    var onEnd: (_ error: String?) -> Void = { _ in }

    private var connection: LineConnection?
    private var ownCertificate = Data()
    /// Of the other computer, for the code it asks
    private var otherShare = Data()
    /// Sent, waiting for the one of the other computer
    private var proof: CodeProof?
    private let timeout = Delay()

    private static let otherVersion = "Actual Control on the other Mac is a different version"

    var isBusy: Bool { connection != nil }

    /// Asks the computer at `host` to connect to `server`; this one is known there as `name`
    func ask(_ host: String, port: UInt16, name: String, server: String, identity: TlsIdentity) {
        guard !isBusy else { return }
        ownCertificate = identity.digest
        proof = nil
        // who answers is not checked here: it is only trusted once it proved that
        // it shows the code the user typed
        let connection = LineConnection(
            to: .hostPort(host: NWEndpoint.Host(host), port: NWEndpoint.Port(rawValue: port) ?? .any),
            using: identity.parameters(isServer: false)
        )
        connection.onOpen = { [weak connection] in
            connection?.send(RemoteMessage(command: RemoteMessage.connect, name: name, server: server).line)
        }
        connection.onLine = { [weak self] in self?.take(RemoteMessage(line: $0)) }
        connection.onClose = { [weak self] in self?.end($0) }
        self.connection = connection
        waitForAnswer(RemoteMessage.timeout)
        Log.info("remote control: asking \(host) to connect to \(server)")
        connection.start()
    }

    func sendCode(_ code: String) {
        guard let connection, let other = connection.otherCertificate else { return }
        proof = CodeProof(code: code, isAsking: true, asking: ownCertificate, asked: other)
        guard let proof, proof.takeOtherShare(otherShare) else { return end(Self.otherVersion) }
        send(RemoteMessage(share: proof.share, proof: proof.proof))
    }

    /// The user agrees with what it asked
    func confirm() {
        send(RemoteMessage(confirm: true))
    }

    func cancel() {
        guard isBusy else { return }
        Log.info("remote control: the request is cancelled")
        close()
    }

    private func send(_ message: RemoteMessage) {
        guard let connection else { return }
        connection.send(message.line)
        waitForAnswer(RemoteMessage.timeout)
    }

    private func waitForAnswer(_ seconds: TimeInterval) {
        timeout.start(seconds) { [weak self] in self?.end("No answer") }
    }

    private func take(_ message: RemoteMessage) {
        if let proof, message.ask != ConnectRequest.Ask.code.rawValue, message.ok != false {
            // it took the code: now it has to prove that it knows it too
            self.proof = nil
            guard let given = message.proof, proof.accepts(given), let certificate = connection?.otherCertificate else {
                return end("It is not the Mac that shows the code")
            }
            return onRecognised(certificate)
        }
        guard let question = message.ask else {
            return end(message.ok == true ? nil : message.error ?? "It refused")
        }
        guard let ask = ConnectRequest.Ask(rawValue: question) else { return end(Self.otherVersion) }
        proof = nil
        otherShare = message.share ?? Data()
        // the other computer gives up first
        waitForAnswer(RemoteMessage.userTimeout + RemoteMessage.timeout)
        onAsk(ask, String((message.server ?? "").prefix(64)), message.wrong ?? 0)
    }

    private func end(_ error: String?) {
        guard isBusy else { return }
        close()
        if let error {
            Log.warning("remote control: the other computer does not connect: \(error)")
        } else {
            Log.info("remote control: the other computer connects")
        }
        onEnd(error)
    }

    private func close() {
        timeout.stop()
        connection?.close()
        connection = nil
        proof = nil
    }
}
