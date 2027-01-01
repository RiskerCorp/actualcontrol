// SPDX-FileCopyrightText: (C) 2027 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.

import ActualControlBridge
@testable import ActualControlApp
import Foundation
import Network

/// The computer asked: it takes the request and does with it what the test says
@MainActor
private final class Asked {
    let listener = RemoteListener()
    weak var last: RemoteRequest?
    var ended = 0

    init(_ identity: TlsIdentity, _ handle: @escaping (RemoteRequest) -> Void) async throws {
        listener.onRequest = { [unowned self] request in
            last = request
            request.onEnd = { [unowned self] in ended += 1 }
            handle(request)
        }
        listener.start(port: 0, identity: identity)
        try await until("it listens") { listener.port != nil }
    }
}

/// The computer that asks
@MainActor
private final class Asking {
    let sender = RemoteSender()
    var asked: [(ask: ConnectRequest.Ask, server: String, wrongCodes: Int)] = []
    /// Nil for a yes
    var answers: [String?] = []
    var recognised: [Data] = []

    init(_ port: UInt16?, _ identity: TlsIdentity) {
        sender.onAsk = { [unowned self] in asked.append(($0, $1, $2)) }
        sender.onEnd = { [unowned self] in answers.append($0) }
        sender.onRecognised = { [unowned self] in recognised.append($0) }
        sender.ask("127.0.0.1", port: port ?? 0, name: "MacBook", server: "MacBook.local", identity: identity)
    }

    convenience init(_ other: Asked, _ identity: TlsIdentity) {
        self.init(other.listener.port, identity)
    }

    var wasRefused: Bool { answers.count == 1 && answers[0] != nil }
    var wasAccepted: Bool { answers.count == 1 && answers[0] == nil }
}

/// A computer that answers what the test says, whatever it is asked
@MainActor
private final class Impostor {
    private let listener: NWListener
    private var connection: LineConnection?

    init(_ identity: TlsIdentity, _ answers: [String]) async throws {
        listener = try NWListener(using: identity.parameters(isServer: true))
        listener.newConnectionHandler = { [unowned self] connection in
            MainActor.assumeIsolated {
                var answers = answers
                let connection = LineConnection(connection)
                self.connection = connection
                connection.onLine = { [unowned connection] _ in
                    if !answers.isEmpty { connection.send(Data(answers.removeFirst().utf8)) }
                }
                connection.start()
            }
        }
        listener.start(queue: .main)
        try await until("the impostor listens") { (listener.port?.rawValue ?? 0) != 0 }
    }

    var port: UInt16? { listener.port?.rawValue }
}

private func identity(_ name: String) throws -> TlsIdentity {
    let path = testFolder.appendingPathComponent(name + ".pem").path
    try CertificateFile.create(atPath: path, bits: 2048, name: name)
    return TlsIdentity(path: path)!
}

/// A code that is not `code`
private func other(than code: String?) -> String {
    code == "0000" ? "0001" : "0000"
}

@MainActor
func remoteControlTests() async {
    guard let here = try? identity("here"), let there = try? identity("there") else {
        return Test.fail("no certificates")
    }

    await Test("what to ask") {
        func ask(_ trusted: Bool, _ shares: Bool, _ usesOther: Bool, _ confirmed: ConnectRequest.Ask?) -> ConnectRequest.Ask? {
            RemoteStanding(isTrusted: trusted, sharesItsOwn: shares, usesOtherServer: usesOther, confirmed: confirmed).nextAsk
        }
        // a stranger types the code, and can't confirm instead
        expect(ask(false, false, false, nil), .code)
        expect(ask(false, true, false, .stopSharing), .code)
        // a free computer just connects
        expect(ask(true, false, false, nil), nil)
        expect(ask(true, true, false, nil), .stopSharing)
        expect(ask(true, true, false, .stopSharing), nil)
        expect(ask(true, false, true, nil), .leaveServer)
        expect(ask(true, false, true, .leaveServer), nil)
        // it became a server meanwhile
        expect(ask(true, true, false, .leaveServer), .stopSharing)
    }

    await Test("the right code") {
        var code: String?
        let other = try await Asked(there) { request in
            request.onRightCode = { [unowned request] in request.answer() }
            code = request.askCode()
        }
        let this = Asking(other, here)
        try await until("it asks the code") { this.asked.count == 1 }
        expect(this.asked[0].ask, .code)
        expect(other.last?.server, "MacBook.local")
        expect(other.last?.name, "MacBook")
        expect(other.last?.certificate, here.digest)
        expect(code?.count, 4)

        this.sender.sendCode(code ?? "")
        try await until("it connects") { this.wasAccepted }
        expect(this.recognised, [there.digest])
    }

    await Test("the right code after a wrong one") {
        var code: String?
        let asked = try await Asked(there) { request in
            request.onRightCode = { [unowned request] in request.answer() }
            code = request.askCode()
        }
        let this = Asking(asked, here)
        try await until("it asks the code") { this.asked.count == 1 }
        expect(this.asked[0].wrongCodes, 0)
        this.sender.sendCode(other(than: code))
        try await until("it asks again") { this.asked.count == 2 }
        expect(this.asked[1].wrongCodes, 1)
        expect(this.recognised, [])
        this.sender.sendCode(code ?? "")
        try await until("it connects") { this.wasAccepted }
    }

    await Test("too many wrong codes") {
        var codes: [String?] = []
        let asked = try await Asked(there) { codes.append($0.askCode()) }
        let this = Asking(asked, here)
        for i in 1...RemoteListener.tries {
            try await until("it asks the code") { this.asked.count == i }
            this.sender.sendCode(other(than: codes[0]))
        }
        try await until("it refuses") { this.wasRefused }

        // asking again right away gives no new code to guess
        let again = Asking(asked, here)
        try await until("it refuses at once") { again.wasRefused }
        expect(again.asked.count, 0)
        expect(codes.count, 2)
        expect(codes.last, .some(nil))
    }

    await Test("wrong codes over several requests") {
        var code: String?
        let asked = try await Asked(there) { code = $0.askCode() }
        // each request gives up before its own last try
        for i in 1..<RemoteListener.tries {
            let this = Asking(asked, here)
            try await until("it asks the code") { this.asked.count == 1 }
            this.sender.sendCode(other(than: code))
            try await until("it asks again") { this.asked.count == 2 }
            this.sender.cancel()
            try await until("the request is gone") { asked.ended == i }
        }
        let last = Asking(asked, here)
        try await until("it asks the code") { last.asked.count == 1 }
        last.sender.sendCode(other(than: code))
        try await until("it refuses") { last.wasRefused }

        let again = Asking(asked, here)
        try await until("it refuses at once") { again.wasRefused }
        expect(again.asked.count, 0)
        expect(code, nil)
    }

    await Test("a code passed on by a computer in between") {
        // the user of "here" types the right code, but on a connection to a computer
        // in between, which passes everything on to the one that shows the code
        let between = Data(repeating: 1, count: 32)
        let this = CodeProof(code: "1234", isAsking: true, asking: here.digest, asked: between)!
        let other = CodeProof(code: "1234", isAsking: false, asking: between, asked: there.digest)!
        expect(this.takeOtherShare(other.share), true)
        expect(other.takeOtherShare(this.share), true)
        expect(other.accepts(this.proof), false)
        expect(this.accepts(other.proof), false)
    }

    await Test("a yes without the code") {
        // at once: it may connect, but it is not known
        let atOnce = try await Impostor(there, [#"{"ok":true}"#])
        let first = Asking(atOnce.port, here)
        try await until("it answers") { first.wasAccepted }
        expect(first.recognised, [])

        // after asking for a code, whatever was typed
        let guess = CodeProof(code: "0000", isAsking: false, asking: Data(), asked: Data())!
        let question = #"{"ask":"code","share":"\#(guess.share.base64EncodedString())"}"#
        let afterCode = try await Impostor(there, [question, #"{"ok":true}"#])
        let second = Asking(afterCode.port, here)
        try await until("it asks the code") { second.asked.count == 1 }
        second.sender.sendCode("1234")
        try await until("it is not believed") { second.wasRefused }
        expect(second.recognised, [])
    }

    await Test("a yes is not a code") {
        var confirmed = 0
        let asked = try await Asked(there) { request in
            request.onConfirmed = { confirmed += 1 }
            _ = request.askCode()
        }
        let this = Asking(asked, here)
        try await until("it asks the code") { this.asked.count == 1 }
        this.sender.confirm()
        try await until("it takes it as a wrong code") { this.asked.count == 2 }
        expect(this.asked[1].wrongCodes, 1)
        expect(confirmed, 0)
    }

    await Test("confirming") {
        let asked = try await Asked(there) { request in
            request.onConfirmed = { [unowned request] in
                request.answer(request.confirmed == .leaveServer ? nil : "something else")
            }
            request.askToConfirm(.leaveServer, server: "Werk")
        }
        let this = Asking(asked, here)
        try await until("it asks") { this.asked.count == 1 }
        expect(this.asked[0].ask, .leaveServer)
        expect(this.asked[0].server, "Werk")
        expect(this.answers.count, 0)
        this.sender.confirm()
        try await until("it connects") { this.wasAccepted }
    }

    await Test("cancelling") {
        let asked = try await Asked(there) { _ = $0.askCode() }
        let this = Asking(asked, here)
        try await until("it asks the code") { this.asked.count == 1 }
        this.sender.cancel()
        // the request goes, and with it the code on that screen
        try await until("the request is gone") { asked.ended == 1 }
        expect(this.answers.count, 0)
        // and the next one is not refused for it
        let again = Asking(asked, here)
        try await until("it asks the code") { again.asked.count == 1 }
    }

    await Test("one at a time") {
        let asked = try await Asked(there) { _ = $0.askCode() }
        let first = Asking(asked, here)
        try await until("it asks the code") { first.asked.count == 1 }
        let second = Asking(asked, here)
        try await until("the second is refused") { second.wasRefused }
        expect(second.asked.count, 0)
        expect(first.answers.count, 0)
    }

    await Test("a port in use") {
        let first = try await Asked(there) { _ in }
        let second = RemoteListener()
        var changes = 0
        second.onChange = { changes += 1 }
        second.start(port: first.listener.port!, identity: there)
        try await until("it says so") { changes == 1 }
        expect(second.port, nil)
        expect(second.isStarting, false)
    }

    await Test("no one there") {
        let this = Asking(1, here)
        try await until("it says so") { this.wasRefused }
    }
}
