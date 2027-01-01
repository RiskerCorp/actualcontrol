// SPDX-FileCopyrightText: (C) 2027 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.

@testable import ActualControlApp
import Foundation

@MainActor
func updateTests() async {
    await Test("an update waits until no one uses this Mac and nothing is copied") {
        let whenUnused = WhenUnused()
        expect(whenUnused.unusedTime() >= 0, true)
        var unusedTime: TimeInterval = 20
        var isBusy = true
        var updates = 0
        whenUnused.unusedTime = { unusedTime }
        whenUnused.isBusy = { isBusy }
        whenUnused.start(every: 0.02) { updates += 1 }

        isBusy = false
        try await Task.sleep(for: .seconds(0.15))
        expect(updates, 0)
        unusedTime = 1000
        isBusy = true
        try await Task.sleep(for: .seconds(0.15))
        expect(updates, 0)
        isBusy = false
        try await until("it updates") { updates > 0 }

        whenUnused.stop()
        let last = updates
        try await Task.sleep(for: .seconds(0.15))
        expect(updates, last)
    }
}
