// SPDX-FileCopyrightText: (C) 2027 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.

import CoreGraphics
import Foundation

/// Does something at a moment that no one uses this Mac
@MainActor
final class WhenUnused {
    /// Since the last key, click or movement, of its own mouse and keyboard or
    /// of those of the server
    var unusedTime: () -> TimeInterval = {
        let any = CGEventType(rawValue: ~0)! // kCGAnyInputEventType
        return min(
            CGEventSource.secondsSinceLastEventType(.hidSystemState, eventType: any),
            CGEventSource.secondsSinceLastEventType(.combinedSessionState, eventType: any)
        )
    }
    /// It is busy with something that goes on without the user
    var isBusy: () -> Bool = { false }

    private let timer = Delay()
    private static let time: TimeInterval = 5 * 60

    /// Again and again, until it is stopped: `action` may fail
    func start(every seconds: TimeInterval = 60, _ action: @escaping @MainActor () -> Void) {
        timer.start(seconds, repeats: true) { [unowned self] in
            if unusedTime() >= Self.time, !isBusy() { action() }
        }
    }

    func stop() {
        timer.stop()
    }
}
