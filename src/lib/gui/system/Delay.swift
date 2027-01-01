// SPDX-FileCopyrightText: (C) 2027 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.

import Foundation

/// Something to do after a while, unless it is stopped or started again
@MainActor
final class Delay {
    private var timer: DispatchSourceTimer?
    private var end = Date.distantPast

    var isRunning: Bool { timer != nil }
    /// Seconds to go
    var remaining: TimeInterval { isRunning ? max(0, end.timeIntervalSinceNow) : 0 }

    func start(_ seconds: TimeInterval, repeats: Bool = false, _ action: @escaping @MainActor () -> Void) {
        stop()
        let timer = DispatchSource.makeTimerSource(queue: .main)
        timer.schedule(deadline: .now() + seconds, repeating: repeats ? .milliseconds(Int(seconds * 1000)) : .never)
        timer.setEventHandler { [weak self] in
            MainActor.assumeIsolated {
                if !repeats { self?.stop() }
                action()
            }
        }
        end = Date(timeIntervalSinceNow: seconds)
        self.timer = timer
        timer.activate()
    }

    func stop() {
        timer?.cancel()
        timer = nil
    }

    isolated deinit {
        timer?.cancel()
    }
}

/// Later on the main thread, after what is going on now
@MainActor
func later(_ seconds: TimeInterval = 0, _ action: @escaping @MainActor () -> Void) {
    DispatchQueue.main.asyncAfter(deadline: .now() + seconds) {
        MainActor.assumeIsolated(action)
    }
}
