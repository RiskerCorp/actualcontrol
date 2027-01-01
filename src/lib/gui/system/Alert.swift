// SPDX-FileCopyrightText: (C) 2026 - 2027 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.

import AppKit

/// A message or question in the middle of the screen
struct Alert: Sendable {
    struct Answer {
        /// Index in `buttons`
        var button: Int
        var isChecked: Bool
    }

    var title: String
    var text = ""
    /// Return presses the first one, Escape the last one
    var buttons = ["OK"]
    /// A checkbox under the text
    var checkbox: String?

    /// Shows it in front of the other apps; the app goes on meanwhile
    @MainActor
    @discardableResult
    func ask() async -> Answer {
        await withCheckedContinuation { continuation in
            // from the run loop and not from the main queue, which would stand
            // still until the answer
            RunLoop.main.perform(inModes: [.common]) {
                MainActor.assumeIsolated {
                    continuation.resume(returning: run())
                }
            }
        }
    }

    /// As `ask()`, for before the app runs: nothing else goes on meanwhile
    @MainActor
    @discardableResult
    func run() -> Answer {
        let alert = NSAlert()
        alert.messageText = title
        alert.informativeText = text
        for button in buttons {
            alert.addButton(withTitle: button)
        }
        if buttons.count > 1 {
            alert.buttons.last?.keyEquivalent = "\u{1b}"
        }
        if let checkbox {
            alert.showsSuppressionButton = true
            alert.suppressionButton?.title = checkbox
        }

        // a menu bar app is not in front by itself. it stays a menu bar app: a
        // regular one would get an icon in the Dock
        NSApplication.shared.activate(ignoringOtherApps: true)
        let response = alert.runModal()
        // stopped from outside, as when the app quits: as if refused
        let isPressed = response.rawValue >= NSApplication.ModalResponse.alertFirstButtonReturn.rawValue
        return Answer(
            button: isPressed
                ? response.rawValue - NSApplication.ModalResponse.alertFirstButtonReturn.rawValue
                : buttons.count - 1,
            isChecked: checkbox != nil && alert.suppressionButton?.state == .on
        )
    }
}
