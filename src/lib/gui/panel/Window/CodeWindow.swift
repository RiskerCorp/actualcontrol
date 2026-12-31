// SPDX-FileCopyrightText: (C) 2026 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.

import AppKit
import IOKit.pwr_mgt
import SwiftUI

/// The code of a Mac that wants to connect, large enough to read from another
/// desk. It needs no click: this Mac may have no mouse. It doesn't take the
/// keyboard from the app in front either.
final class CodeWindow: NSPanel {
    init(code: String, computer: String, onCancel: @escaping () -> Void) {
        super.init(
            contentRect: .zero,
            styleMask: [.titled, .fullSizeContentView, .nonactivatingPanel],
            backing: .buffered,
            defer: false
        )
        titleVisibility = .hidden
        titlebarAppearsTransparent = true
        for button in [NSWindow.ButtonType.closeButton, .miniaturizeButton, .zoomButton] {
            standardWindowButton(button)?.isHidden = true
        }
        isMovableByWindowBackground = true
        isOpaque = false
        backgroundColor = .clear
        level = .screenSaver
        collectionBehavior = [.canJoinAllSpaces, .fullScreenAuxiliary, .stationary]
        isReleasedWhenClosed = false
        hidesOnDeactivate = false

        let background = NSVisualEffectView()
        background.material = .popover
        background.blendingMode = .behindWindow
        background.state = .active
        let hosting = NSHostingView(rootView: CodeView(code: code, computer: computer, onCancel: onCancel))
        hosting.safeAreaRegions = []
        hosting.autoresizingMask = [.width, .height]
        background.addSubview(hosting)
        contentView = background
        setContentSize(hosting.fittingSize)
        hosting.frame = background.bounds
    }

    /// In the middle of the screen with the menu bar, which wakes up for it
    func show() {
        var assertion = IOPMAssertionID(0)
        IOPMAssertionDeclareUserActivity("Actual Control shows a code" as CFString, kIOPMUserActiveLocal, &assertion)
        if let area = NSScreen.screens.first?.visibleFrame {
            setFrameOrigin(NSPoint(x: area.midX - frame.width / 2, y: area.midY - frame.height / 2))
        }
        orderFrontRegardless()
    }
}

struct CodeView: View {
    let code: String
    let computer: String
    let onCancel: () -> Void

    var body: some View {
        VStack(spacing: 0) {
            Text("Type this code on \(computer)")
                .font(.title)
                .fontWeight(.semibold)
                .multilineTextAlignment(.center)
            Text(code)
                .font(.system(size: 128, weight: .bold, design: .rounded))
                .monospacedDigit()
                .kerning(12)
                .padding(.leading, 12) // the kerning after the last digit
                .accessibilityLabel(Text(code.map(String.init).joined(separator: " ")))
            Text("This Mac will then use the keyboard and mouse of \(computer).")
                .font(.title3)
                .foregroundStyle(.secondary)
                .multilineTextAlignment(.center)
            Button("Cancel", action: onCancel)
                .controlSize(.large)
                .padding(.top, 24)
        }
        .padding(32)
        .frame(width: 520)
    }
}
