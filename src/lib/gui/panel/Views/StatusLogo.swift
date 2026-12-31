// SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.

import SwiftUI

/// The small logo next to the status text: green while waiting or connected,
/// with the pointer moving out of the screen and back while connecting or
/// connected
struct StatusLogo: View {
    let phase: ConnectionPhase

    @Environment(\.accessibilityReduceMotion) private var reduceMotion

    var body: some View {
        TimelineView(.animation(paused: !phase.isMoving || reduceMotion)) { timeline in
            let color: Color = phase.isGreen ? .green : .primary
            LogoMark(pointer: color, screen: color, reach: reach(at: timeline.date))
        }
        .frame(width: 18, height: 18)
        .accessibilityHidden(true)
    }

    private func reach(at date: Date) -> CGFloat {
        guard phase.isMoving, !reduceMotion else { return 0 }
        let turns = date.timeIntervalSinceReferenceDate / LogoGeometry.secondsPerMove
        // out and back, slowing down at both ends
        return (1 - cos(2 * .pi * turns)) / 2
    }
}
