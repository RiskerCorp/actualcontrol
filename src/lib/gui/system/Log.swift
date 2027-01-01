// SPDX-FileCopyrightText: (C) 2024 Synergy App Ltd
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

import ActualControlBridge
import Foundation
import Synchronization

/// Messages go to the terminal, and errors also to the screen
enum Log {
    private static let showsDebug = Mutex(false)
    private static let errors = Mutex(Errors())

    private struct Errors {
        var isShown = false
        var ignored: Set<String> = []
    }

    /// Shows debug messages too when the settings say so, and takes the
    /// messages of the C++ code
    static func start() {
        SettingsFile.setMessageHandler { level, message in
            write(level, message, in: nil)
        }
        // before this, not in `write`: loading the settings also logs
        let debug = SettingsFile.bool(.showDebugMessages)
        showsDebug.withLock { $0 = debug }
    }

    static func debug(_ message: @autoclosure () -> String) {
        if showsDebug.withLock({ $0 }) { write(.debug, message(), in: nil) }
    }

    static func info(_ message: String) {
        write(.info, message, in: nil)
    }

    static func warning(_ message: String) {
        write(.warning, message, in: nil)
    }

    static func error(_ message: String, file: String = #fileID, line: Int = #line) {
        write(.error, message, in: "\(file):\(line)")
    }

    private static func write(_ level: MessageLevel, _ message: String, in place: String?) {
        if level == .debug, !showsDebug.withLock({ $0 }) { return }
        let time = Date.ISO8601FormatStyle(includingFractionalSeconds: true, timeZone: .current)
            .year().month().day().time(includingFractionalSeconds: true).format(Date())
        let name = switch level {
        case .debug: "DEBUG"
        case .info: "INFO"
        case .warning: "WARNING"
        default: "CRITICAL"
        }
        let text = "[\(time)] \(name): \(message)\n" + (place.map { "\t\($0)\n" } ?? "")
        let output = level == .warning || level == .error ? FileHandle.standardError : .standardOutput
        try? output.write(contentsOf: Data(text.utf8))
        if level == .error { show(message, in: place) }
    }

    /// One at a time; the others are in the log
    private static func show(_ message: String, in place: String?) {
        let isNew = errors.withLock { errors in
            guard !errors.isShown, !errors.ignored.contains(message) else { return false }
            errors.isShown = true
            return true
        }
        guard isNew else { return }
        Task { @MainActor in
            let answer = await Alert(
                title: "Something went wrong in \(AppInfo.name)",
                text: """
                Please report it, with this text, at \(AppInfo.helpAddress)

                v\(AppInfo.shortVersion)
                \(message)
                \(place ?? "")
                """,
                checkbox: "Don't show this again"
            ).ask()
            errors.withLock { errors in
                errors.isShown = false
                if answer.isChecked { errors.ignored.insert(message) }
            }
        }
    }
}
