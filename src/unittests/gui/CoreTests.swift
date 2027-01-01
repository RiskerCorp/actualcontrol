// SPDX-FileCopyrightText: (C) 2027 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.

import ActualControlBridge
@testable import ActualControlApp
import Foundation

/// A program that stands in for the core; it notes each start in `starts`
@MainActor
private final class FakeCore {
    let process = CoreProcess()
    private let notes: URL

    init(_ name: String, _ script: String) throws {
        notes = testFolder.appendingPathComponent(name + ".starts")
        let program = testFolder.appendingPathComponent(name)
        try "#!/bin/sh\necho start >> '\(notes.path)'\n\(script)\n".write(to: program, atomically: true, encoding: .utf8)
        try FileManager.default.setAttributes([.posixPermissions: 0o755], ofItemAtPath: program.path)
        process.executable = program
        process.mode = .client
        process.isAllowed = { true }
    }

    var starts: Int {
        (try? String(contentsOf: notes, encoding: .utf8))?.split(separator: "\n").count ?? 0
    }
}

@MainActor
func coreTests() async {
    await Test("a core that ends by itself starts again") {
        let core = try FakeCore("ends", "sleep 0.1")
        core.process.start()
        expect(core.process.state, .started)
        try await until("it waits to start again") { core.process.state == .retryPending }
        try await until("it started again") { core.starts == 2 }
        await core.process.end()
        expect(core.process.state, .stopped)
    }

    // as while the Mac sleeps and has no display: the connection comes back by itself
    for (name, script) in [("fails", "exit 1"), ("crashes", "kill -KILL $$")] {
        await Test("a core that \(name) starts again, until it is stopped") {
            let core = try FakeCore(name, script)
            core.process.delayAfterFailure = 0.05
            let start = ContinuousClock.now
            core.process.start()
            try await until("it started again and again") { core.starts == 4 }
            // longer each time: 0.05, 0.1 and 0.2
            expect(ContinuousClock.now - start >= .seconds(0.35), true)
            try await until("it waits to start again") { core.process.state == .retryPending }
            core.process.stop()
            expect(core.process.state, .stopped)
            try await Task.sleep(for: .seconds(0.5))
            expect(core.starts, 4)
        }
    }

    await Test("a core without the permission for the mouse and keyboard waits for it") {
        let core = try FakeCore("forbidden", "exit 1")
        core.process.delayAfterFailure = 0.05
        var isAllowed = true
        core.process.isAllowed = { isAllowed }
        core.process.start()
        isAllowed = false
        try await until("it waits to start again") { core.process.state == .retryPending }
        try await Task.sleep(for: .seconds(0.5))
        expect(core.starts, 1)
        expect(core.process.state, .retryPending)
        isAllowed = true
        try await until("it started again") { core.starts == 2 }
        core.process.stop()
    }

    await Test("restarting waits for the end of the last one") {
        let core = try FakeCore("restarts", "trap 'sleep 0.3; exit 0' TERM; while :; do sleep 0.05; done")
        core.process.start()
        try await until("it started") { core.starts == 1 }
        core.process.restart()
        expect(core.process.state, .stopping)
        try await until("it started again") { core.starts == 2 }
        expect(core.process.state, .started)
        await core.process.end()
        expect(core.process.state, .stopped)
    }

    await Test("nothing starts it again once the app quits") {
        let core = try FakeCore("quits", "trap 'exit 0' TERM; while :; do sleep 0.05; done")
        core.process.start()
        try await until("it started") { core.starts == 1 }
        // as when the user just chose another mode
        core.process.onStateChange = { if $0 == .stopped { core.process.start() } }
        core.process.stop()
        await core.process.end()
        try await Task.sleep(for: .seconds(0.3))
        expect(core.process.state, .stopped)
        expect(core.starts, 1)
    }

    await Test("a core that is not there") {
        let core = CoreProcess()
        core.executable = testFolder.appendingPathComponent("nothing")
        core.mode = .client
        core.isAllowed = { true }
        var failures = 0
        core.onStartFailed = { failures += 1 }
        core.start()
        expect(failures, 1)
        expect(core.state, .stopped)
    }

    await Test("messages of the core") {
        expect(CoreMessage(command: "connectedClients", arguments: ""), .connectedClients([]))
        expect(CoreMessage(command: "connectedClients", arguments: "mini,book"), .connectedClients(["mini", "book"]))
        expect(CoreMessage(command: "peerFingerprint", arguments: "AB:01 Mac mini"), .peerFingerprint(hex: "AB01", name: "Mac mini"))
        expect(CoreMessage(command: "peerFingerprint", arguments: "ab01"), .peerFingerprint(hex: "ab01", name: ""))
        expect(CoreMessage(command: "touchIdRequest", arguments: "7:unlock: mini"), .touchIdRequest(nonce: "7", reason: "unlock: mini"))
        expect(CoreMessage(command: "connectionState", arguments: "Listening"), .connectionState(.listening))
        expect(CoreMessage(command: "copyingFiles", arguments: "1"), .copyingFiles(true))
        expect(CoreMessage(command: "copyingFiles", arguments: "0"), .copyingFiles(false))
    }
}
