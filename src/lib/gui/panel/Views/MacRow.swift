// SPDX-FileCopyrightText: (C) 2026 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.

import SwiftUI

/// What the two lists of Macs share
enum MacRow {
    static let height: CGFloat = 38
}

/// Green means connected, and nothing else
struct ConnectedLabel: View {
    var body: some View {
        HStack(spacing: 5) {
            Image(systemName: "checkmark")
                .font(.caption.bold())
                .accessibilityHidden(true)
            Text("Connected")
        }
        .foregroundStyle(.green)
    }
}

struct LookingForMacs: View {
    var body: some View {
        HStack(spacing: 8) {
            ProgressView()
                .controlSize(.small)
            Text("Looking for other Macs…")
                .foregroundStyle(.secondary)
        }
        .frame(minHeight: MacRow.height)
        .accessibilityElement(children: .combine)
    }
}

/// A question under the row it is about, with its answer right there
struct InlineQuestion: View {
    let text: LocalizedStringKey
    let confirm: LocalizedStringKey
    let onConfirm: () -> Void
    let onCancel: () -> Void

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            Text(text)
                .font(.callout)
                .foregroundStyle(.secondary)
                .fixedSize(horizontal: false, vertical: true)
            HStack(spacing: 8) {
                Spacer()
                Button("Cancel", action: onCancel)
                Button(confirm, action: onConfirm)
                    .buttonStyle(.borderedProminent)
            }
        }
        .padding(.bottom, 10)
    }
}
