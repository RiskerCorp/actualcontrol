// SPDX-FileCopyrightText: (C) 2026 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.

import SwiftUI

/// The one choice this Mac has: whose keyboard and mouse it uses. Its own, and
/// it is the server; another Mac's, and it is a client of that Mac.
struct KeyboardSourceList: View {
    let model: PanelModel

    private var state: PanelState { model.state }

    private var sources: [KeyboardSource] {
        var sources = [KeyboardSource.thisMac]
        sources += state.servers.filter { !$0.isClient }.map { .server(address: $0.address, name: $0.name) }
        if let current = state.keyboardSource, !sources.contains(current) {
            sources.append(current) // not on the network right now
        }
        return sources
    }

    var body: some View {
        ForEach(Array(sources.enumerated()), id: \.offset) { index, source in
            if index > 0 {
                Divider()
            }
            KeyboardSourceRow(
                name: name(of: source),
                isSelected: source == state.keyboardSource,
                phase: isServer(source) ? state.phase : nil
            ) {
                model.choose(source)
            }
            if source == model.pendingSource {
                InlineQuestion(
                    text: question,
                    confirm: "Use \(name(of: source))",
                    onConfirm: model.confirmPendingSource,
                    onCancel: model.dropPendingSource
                )
            }
        }
        if sources.count == 1 && state.mode != .server {
            Divider()
            LookingForMacs()
        }
    }

    /// What stops working, whichever Mac is chosen
    private var question: LocalizedStringKey {
        let macs = state.connectedMacs.formatted(.list(type: .and))
        return state.mode == .server
            ? "This Mac's keyboard and mouse stop working on \(macs)."
            : "The keyboard and mouse of \(macs) stop working here."
    }

    private func isServer(_ source: KeyboardSource) -> Bool {
        source != .thisMac
    }

    private func name(of source: KeyboardSource) -> String {
        switch source {
        case .thisMac: String(localized: "This Mac")
        case .server(_, let name): name
        }
    }
}

/// A Mac to choose, with a radio button, and its connection when it is chosen
private struct KeyboardSourceRow: View {
    let name: String
    let isSelected: Bool
    /// nil on this Mac, which needs no connection
    let phase: ConnectionPhase?
    let action: () -> Void

    @State private var isHovered = false

    var body: some View {
        Button(action: action) {
            HStack(spacing: 10) {
                RadioMark(isOn: isSelected)
                Text(name)
                    .lineLimit(1)
                    .truncationMode(.middle)
                Spacer(minLength: 8)
                if isSelected, let phase {
                    switch phase {
                    case .connected: ConnectedLabel()
                    case .connecting, .waiting: ProgressView().controlSize(.small)
                    case .idle: Text("Not connected").foregroundStyle(.secondary)
                    }
                }
            }
            .frame(minHeight: MacRow.height)
            .contentShape(.rect)
        }
        .buttonStyle(.plain)
        .onHover { isHovered = $0 }
        .accessibilityAddTraits(isSelected ? .isSelected : [])
        .background {
            if isHovered && !isSelected {
                RoundedRectangle(cornerRadius: 6)
                    .fill(.fill.tertiary)
                    .padding(.horizontal, -6)
                    .padding(.vertical, 3)
            }
        }
    }
}

private struct RadioMark: View {
    let isOn: Bool

    var body: some View {
        Circle()
            .fill(isOn ? AnyShapeStyle(.tint) : AnyShapeStyle(.fill.quaternary))
            .overlay {
                if isOn {
                    Circle().fill(.white).padding(5)
                } else {
                    Circle().strokeBorder(.secondary, lineWidth: 1)
                }
            }
            .frame(width: 16, height: 16)
            .accessibilityHidden(true)
    }
}
