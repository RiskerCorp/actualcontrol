// SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit file added: 2026-11-04 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

import ActualControlBridge
import Foundation

/// The request of a server to connect to it, waiting for the answer of this
/// computer (see RemoteMessage)
@MainActor
final class RemoteRequest {
    /// The computer that asks
    let name: String
    /// The server to connect to, host[:port]
    let server: String
    /// SHA-256 of the certificate of the computer that asks
    let certificate: Data
    /// What its user confirmed last
    private(set) var confirmed: ConnectRequest.Ask?

    /// The user typed the code of `askCode()`
    var onRightCode: () -> Void = {}
    /// The user agreed with `askToConfirm(_:)`
    var onConfirmed: () -> Void = {}
    /// Answered, or the other computer is gone
    var onEnd: () -> Void = {}

    private weak var listener: RemoteListener?
    private let connection: LineConnection
    private let ownCertificate: Data
    /// Four digits, shown here and typed on the computer that asks
    private let code = String(format: "%04d", Int.random(in: 0..<10_000))
    private var proof: CodeProof?
    private var wrongCodes = 0
    /// Waiting for the answer to this
    private var asked: ConnectRequest.Ask?
    private var isEnded = false
    private let timeout = Delay()

    init(
        _ listener: RemoteListener, _ connection: LineConnection, name: String, server: String,
        ownCertificate: Data, certificate: Data
    ) {
        self.listener = listener
        self.connection = connection
        self.ownCertificate = ownCertificate
        self.certificate = certificate
        let server = String(server.trimmingCharacters(in: .whitespacesAndNewlines).prefix(255))
        self.server = server.isEmpty ? connection.otherAddress : server
        let name = String(name.trimmingCharacters(in: .whitespacesAndNewlines).prefix(64))
        self.name = name.isEmpty ? self.server : name
    }

    /// Asks for the code returned, to show on this computer's screen. Nil if it
    /// was refused: too many wrong codes just now, or another Mac is asked already
    func askCode() -> String? {
        guard !isEnded, let listener else { return nil }
        guard !listener.givesNoCode else {
            answer("Too many wrong codes. Try again in a minute.")
            return nil
        }
        ask(.code)
        return isEnded ? nil : code
    }

    /// Asks the user of the other computer to confirm `ask`; `server`: the one
    /// this computer uses now
    func askToConfirm(_ ask: ConnectRequest.Ask, server: String?) {
        self.ask(ask, server: server)
    }

    /// Sends the answer: this computer connects, or `error`, for the user of the
    /// computer that asks
    func answer(_ error: String? = nil) {
        guard !isEnded else { return }
        connection.finish(with: RemoteMessage(ok: error == nil, error: error).line)
        closed()
    }

    /// The connection is gone
    func closed() {
        guard !isEnded else { return }
        isEnded = true
        timeout.stop()
        listener?.ended(self, connection)
        onEnd()
    }

    private func ask(_ ask: ConnectRequest.Ask, server: String? = nil) {
        guard !isEnded, let listener else { return }
        guard listener.letAsk(self) else { return answer("It is busy with another Mac") }
        if !timeout.isRunning {
            timeout.start(RemoteMessage.userTimeout) { [weak self] in self?.answer("It took too long. Try again.") }
        }
        asked = ask

        var question = RemoteMessage(server: server, ask: ask.rawValue)
        if ask == .code {
            proof = CodeProof(code: code, isAsking: false, asking: certificate, asked: ownCertificate)
            question.wrong = wrongCodes
            question.share = proof?.share
        }
        connection.send(question.line)
    }

    func take(_ message: RemoteMessage) {
        guard !isEnded, let asked else { return } // nothing was asked
        self.asked = nil
        guard asked == .code else {
            guard message.confirm == true else { return answer("Not confirmed") }
            confirmed = asked
            return onConfirmed()
        }

        if let proof, let share = message.share, let given = message.proof,
           proof.takeOtherShare(share), proof.accepts(given) {
            listener?.codeWasRight()
            connection.send(RemoteMessage(proof: proof.proof).line)
            return onRightCode()
        }
        wrongCodes += 1
        if listener?.codeWasWrong() == true {
            ask(.code)
        } else {
            answer("Too many wrong codes. Try again in a minute.")
        }
    }
}
