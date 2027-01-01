// SPDX-FileCopyrightText: (C) 2027 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.

import SwiftUI

/// Whether the app updates by itself, and a button to do it now
struct UpdateRows: View {
    let model: PanelModel
    let updates: UpdateOptions

    var body: some View {
        OptionToggle(
            title: "Update automatically",
            detail: "Installs a new version while no one uses this Mac",
            isOn: Binding(get: { updates.isAutomatic }, set: model.setAutomaticUpdates)
        )
        Divider()
        HStack(spacing: 8) {
            Text(status)
                .lineLimit(1)
            Spacer(minLength: 8)
            Button(updates.readyVersion == nil ? "Check for Updates" : "Install Now", action: model.updateNow)
        }
        .frame(minHeight: MacRow.height)
    }

    private var status: LocalizedStringKey {
        if let version = updates.readyVersion { return "Version \(version) is ready" }
        guard let date = updates.lastCheck else { return "Not checked yet" }
        return "Checked \(date.formatted(date: .abbreviated, time: .shortened))"
    }
}
