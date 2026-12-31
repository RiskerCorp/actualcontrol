// SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.

import SwiftUI

/// Server mode: the Macs that use this Mac's keyboard and mouse, then the ones
/// that can. "Connect" makes another Mac use them, whatever it does now; it
/// never changes what this Mac does.
struct OtherMacs: View {
    let model: PanelModel

    var body: some View {
        let connected = model.state.arrangement.connectedClients
        if connected.isEmpty && model.state.servers.isEmpty {
            LookingForMacs()
        }
        ForEach(Array(connected.enumerated()), id: \.element.id) { index, mac in
            if index > 0 {
                Divider()
            }
            HStack(spacing: 8) {
                Text(mac.name)
                    .lineLimit(1)
                    .truncationMode(.middle)
                Spacer(minLength: 8)
                ConnectedLabel()
            }
            .frame(minHeight: MacRow.height)
            .accessibilityElement(children: .combine)
        }
        ForEach(Array(model.state.servers.enumerated()), id: \.element.id) { index, mac in
            if index > 0 || !connected.isEmpty {
                Divider()
            }
            FoundMacRow(model: model, mac: mac)
        }
    }
}

/// A Mac that is not connected: "Connect", and under it what it asks back
private struct FoundMacRow: View {
    let model: PanelModel
    let mac: FoundServer

    private var request: ConnectRequest? {
        model.state.connectRequest.flatMap { $0.address == mac.address ? $0 : nil }
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 0) {
            HStack(spacing: 8) {
                Text(mac.name)
                    .lineLimit(1)
                    .truncationMode(.middle)
                    .help(mac.detail)
                Spacer(minLength: 8)
                if mac.isChanging || (request?.isOpen == true && request?.ask == nil) {
                    ProgressView()
                        .controlSize(.small)
                        .accessibilityLabel(Text("Waiting for \(mac.name)"))
                } else if mac.canConnect && request?.ask == nil {
                    Button("Connect") {
                        model.connectClient(mac.address)
                    }
                    .disabled(model.state.connectRequest?.isOpen == true)
                    .help(String(localized: "\(mac.name) will use the keyboard and mouse of this Mac"))
                }
            }
            .frame(minHeight: MacRow.height)
            if let error = request?.error {
                Text(error)
                    .font(.callout)
                    .foregroundStyle(.red)
                    .fixedSize(horizontal: false, vertical: true)
                    .padding(.bottom, 10)
            }
            if let request, let ask = request.ask {
                question(ask, request)
            }
        }
    }

    @ViewBuilder
    private func question(_ ask: ConnectRequest.Ask, _ request: ConnectRequest) -> some View {
        switch ask {
        case .code:
            CodeEntry(
                name: mac.name,
                wrongCodes: request.wrongCodes ?? 0,
                onEnter: { model.answerConnectClient(code: $0) },
                onCancel: model.cancelConnectClient
            )
        case .leaveServer:
            InlineQuestion(
                text: "\(mac.name) now uses the keyboard and mouse of \(request.server ?? ""). Use this Mac's instead?",
                confirm: "Connect",
                onConfirm: { model.answerConnectClient() },
                onCancel: model.cancelConnectClient
            )
        case .stopSharing:
            InlineQuestion(
                text: "\(mac.name) now shares its own keyboard and mouse. Use this Mac's instead?",
                confirm: "Connect",
                onConfirm: { model.answerConnectClient() },
                onCancel: model.cancelConnectClient
            )
        }
    }
}
