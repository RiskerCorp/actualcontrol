// SPDX-FileCopyrightText: (C) 2025 - 2026 Chris Rizzitello <sithlord48@gmail.com>
// SPDX-FileCopyrightText: (C) 2024 - 2025 Synergy App Ltd
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

import ActualControlBridge
import ApplicationServices
import Foundation

/// Runs the core: the program that takes over the mouse and keyboard
@MainActor
final class CoreProcess {
    /// What the core does changed
    var onStateChange: (ProcessState) -> Void = { _ in }
    var onConnectionChange: () -> Void = {}
    /// Except for the connection state
    var onMessage: (CoreMessage) -> Void = { _ in }
    var onStartFailed: () -> Void = {}
    /// The configuration file a server starts with
    var serverConfiguration: () -> String = { "" }
    /// Whether the user lets it take over the mouse and keyboard
    var isAllowed: () -> Bool = { AXIsProcessTrusted() }

    var mode = CoreMode.none
    private(set) var state = ProcessState.stopped {
        didSet {
            guard state != oldValue else { return }
            Log.debug("the core is \(state)")
            // not in the middle of what changes it
            later { [self, state] in onStateChange(state) }
        }
    }
    private(set) var connectionState = ConnectionState.disconnected {
        didSet {
            if connectionState != oldValue { onConnectionChange() }
        }
    }

    private var process: Process?
    private var connection: CoreConnection?
    /// Starts it again after it stopped by itself
    private let restartDelay = Delay()
    private let connectDelay = Delay()
    /// Ends it when it doesn't stop by itself
    private let stopTimeout = Delay()
    private var startsWhenEnded = false
    /// The app quits: nothing starts it again
    private(set) var isEnding = false
    /// Told once it runs no more
    private var whenStopped: [() -> Void] = []

    private static let delay: TimeInterval = 1
    /// Before it starts again after it failed, which it may do for as long as
    /// this Mac has no display, or no network. Twice as long after each failure
    /// in a row: what caused it may not pass by itself
    var delayAfterFailure: TimeInterval = 5
    private static let longestDelay: TimeInterval = 60
    private var failures = 0
    private var startTime = Date.distantPast

    /// Next to the one of the app
    var executable = Bundle.main.executableURL!.deletingLastPathComponent().appendingPathComponent(AppInfo.coreName)

    func start() {
        guard !isEnding, mode != .none, state == .stopped || state == .retryPending else {
            return Log.warning("not starting the core: it is \(state), as a \(mode)")
        }
        // without it a client would connect, and be gone a second later
        guard isAllowed() else { return startLater(delayAfterFailure) }
        Log.info("starting the core as a \(mode)")
        restartDelay.stop()
        state = .starting
        connectionState = .connecting

        do {
            if mode == .server { try writeServerConfiguration() }
            if SettingsFile.bool(.logsToFile) {
                let file = URL(fileURLWithPath: SettingsFile.string(.logFile))
                try? FileManager.default.createDirectory(
                    at: file.deletingLastPathComponent(), withIntermediateDirectories: true
                )
                Log.info("log file: \(file.path)")
            }
            try run()
        } catch {
            Log.warning("could not start the core: \(error.localizedDescription)")
            process = nil
            state = .stopped
            connectionState = .disconnected
            return onStartFailed()
        }
        state = .started
        startTime = Date()
        // it needs a moment before it listens
        connectDelay.start(Self.delay) { [weak self] in self?.connect() }
    }

    func stop() {
        Log.info("stopping the core")
        startsWhenEnded = false
        failures = 0
        switch state {
        case .stopped, .stopping:
            break
        case .retryPending, .starting:
            restartDelay.stop()
            state = .stopped
        case .started:
            state = .stopping
            connectDelay.stop()
            if let connection, connection.isConnected {
                connection.send(.stop)
                stopTimeout.start(Self.delay) { [weak self] in
                    Log.warning("the core did not stop in time")
                    self?.process?.terminate()
                }
            } else {
                process?.terminate()
            }
        }
        connectionState = .disconnected
    }

    /// Stops it and then starts it
    func restart() {
        stop()
        if process == nil {
            start()
        } else {
            startsWhenEnded = true
        }
    }

    /// For when the app quits: returns once the core has stopped
    func end() async {
        isEnding = true
        stop()
        guard process != nil else { return }
        await withCheckedContinuation { continuation in
            whenStopped.append { continuation.resume() }
            // it holds the mouse and keyboard: never leave it behind
            later(3 * Self.delay) { [weak self] in
                guard let process = self?.process, process.isRunning else { return }
                kill(process.processIdentifier, SIGKILL)
            }
        }
    }

    /// Has it take changed settings, and the server's arrangement, without
    /// disconnecting
    func reload() {
        guard state == .started else { return }
        guard let connection, connection.isConnected else { return restart() }
        do {
            if mode == .server { try writeServerConfiguration() }
            connection.send(.reload)
        } catch {
            restart()
        }
    }

    func send(_ request: CoreConnection.Request) {
        if let connection, connection.isConnected { connection.send(request) }
    }

    private func writeServerConfiguration() throws {
        // a user with a configuration file of their own writes it themself
        if !SettingsFile.bool(.hasOwnConfigFile) {
            try serverConfiguration().write(toFile: SettingsFile.ownServerConfigFile, atomically: true, encoding: .utf8)
        }
        _ = try FileHandle(forReadingFrom: URL(fileURLWithPath: SettingsFile.serverConfigFile))
    }

    private func run() throws {
        let process = Process()
        process.executableURL = executable
        process.arguments = [mode.rawValue]
        process.standardInput = FileHandle.nullDevice
        // its log goes where the one of the app goes
        process.terminationHandler = { process in
            DispatchQueue.main.async {
                MainActor.assumeIsolated { [weak self] in self?.ended(process) }
            }
        }
        try process.run()
        self.process = process
    }

    private func ended(_ process: Process) {
        guard process === self.process else { return }
        self.process = nil
        stopTimeout.stop()
        connectDelay.stop()
        connection?.close()
        connection = nil
        connectionState = .disconnected
        defer {
            whenStopped.forEach { $0() }
            whenStopped = []
        }

        let exitCode = process.terminationReason == .exit ? Int(process.terminationStatus) : nil
        if startsWhenEnded {
            startsWhenEnded = false
            state = .stopped
            start()
        } else if exitCode == AppInfo.exitDuplicate {
            state = .stopped
            replaceOther()
        } else if state == .started {
            // without end: only the user stops it
            guard exitCode != 0 else { return startLater(Self.delay) }
            Log.warning("the core ended with \(process.terminationStatus)")
            if Date().timeIntervalSince(startTime) > Self.longestDelay { failures = 0 }
            startLater(min(delayAfterFailure * pow(2, Double(failures)), Self.longestDelay))
            failures += 1
        } else {
            state = .stopped
        }
    }

    private func startLater(_ seconds: TimeInterval) {
        state = .retryPending
        restartDelay.start(seconds) { [weak self] in self?.start() }
    }

    private func connect() {
        let connection = CoreConnection()
        connection.onEvent = { [weak self] event in
            switch event {
            case .message(.connectionState(let state)): self?.connectionState = state
            case .message(let message): self?.onMessage(message)
            case .stopping, .failed: self?.connection = nil
            case .connected, .otherVersion: break
            }
        }
        self.connection = connection
        connection.open()
    }

    /// A core runs already, as after a crash of the app: one of this version may
    /// go on, another one makes way
    private func replaceOther() {
        Log.info("a core runs already")
        let other = CoreConnection()
        other.onEvent = { [weak self, other] event in
            switch event {
            case .connected:
                Log.info("it is of this version: leaving it running")
                other.close()
            case .otherVersion:
                Log.info("it is of another version: stopping it")
                other.send(.stop)
                return
            case .stopping, .failed:
                // it makes way, or is ending already
                if let self, state == .stopped { startLater(Self.delay) }
            case .message:
                return
            }
            other.onEvent = { _ in } // it kept itself until here
        }
        other.open()
    }
}
