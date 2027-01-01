// SPDX-FileCopyrightText: (C) 2026 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.

import SwiftUI

/// A settings row: how far this Mac scrolls with the server's mouse or trackpad
struct ScrollSpeedOption: View {
    let model: PanelModel

    /// The normal speed is in the middle
    private static let speeds = [0.25, 0.5, 0.75, 1, 1.5, 2, 3]

    private var speed: Double { model.state.client.scrollSpeed }

    /// Place of the speed on the slider; the nearest one for another speed,
    /// from the settings file
    private var position: Binding<Double> {
        Binding(
            get: {
                let nearest = Self.speeds.indices.min { abs(Self.speeds[$0] - speed) < abs(Self.speeds[$1] - speed) }
                return Double(nearest ?? 0)
            },
            set: { model.setScrollSpeed(Self.speeds[Int($0.rounded())]) }
        )
    }

    private var speedText: Text { Text("\(speed.formatted(.number.precision(.fractionLength(0...2))))×") }

    var body: some View {
        VStack(alignment: .leading, spacing: 6) {
            HStack(alignment: .firstTextBaseline) {
                VStack(alignment: .leading, spacing: 2) {
                    Text("Scroll speed")
                    Text("How far this Mac scrolls with the server's mouse or trackpad")
                        .font(.caption)
                        .foregroundStyle(.secondary)
                        .fixedSize(horizontal: false, vertical: true)
                }
                Spacer()
                speedText
                    .monospacedDigit()
                    .foregroundStyle(.secondary)
            }
            .accessibilityHidden(true)
            Slider(value: position, in: 0...Double(Self.speeds.count - 1), step: 1) {
                Text("Scroll speed")
            } minimumValueLabel: {
                Text("Slow").font(.caption).foregroundStyle(.secondary)
            } maximumValueLabel: {
                Text("Fast").font(.caption).foregroundStyle(.secondary)
            }
            .labelsHidden()
            .controlSize(.small)
            .accessibilityValue(speedText)
        }
        .padding(.vertical, 8)
    }
}
