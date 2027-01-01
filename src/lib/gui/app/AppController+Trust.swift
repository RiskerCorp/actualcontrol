// SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
// SPDX-FileCopyrightText: (C) 2024 - 2026 Chris Rizzitello <sithord48@gmail.com>
// SPDX-FileCopyrightText: (C) 2012 - 2024 Synergy App Ltd
// SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

import ActualControlBridge
import Foundation

/// Which computers to trust
extension AppController {
    /// A computer connects with a certificate this one doesn't know: asks the user
    /// about it, once. `name` is empty when the certificate has none.
    func checkCertificate(_ hex: String, of name: String) async {
        let mode = core.mode
        guard let certificate = Data(hex: hex), !checkedCertificates[mode, default: []].contains(hex) else { return }
        let isClient = mode == .client
        let trusted = isClient ? SettingsFile.trustedServersFile : SettingsFile.trustedClientsFile
        guard !TrustedComputers.file(trusted, contains: certificate) else { return }

        checkedCertificates[mode, default: []].insert(hex)
        // no more tries meanwhile
        if isClient { core.stop() }
        guard await askToTrust(name, isServer: isClient) else {
            return Log.info("refused: \(name.isEmpty ? hex : name)")
        }
        guard TrustedComputers.file(trusted, add: certificate) else {
            Log.error("could not write \(trusted)")
            return core.stop()
        }
        checkedCertificates[mode]?.remove(hex)
        // the user may have chosen something else meanwhile
        if isClient, core.mode == .client { startCore() }
    }

    private func askToTrust(_ name: String, isServer: Bool) async -> Bool {
        var name = name
        // a server is known by the name it was picked by
        if name.isEmpty, isServer { name = foundServer?.name ?? serverAddress }
        let alert = if isServer {
            Alert(title: name.isEmpty ? "Connect to this server?" : "Connect to \(name)?", buttons: ["Yes", "No"])
        } else {
            Alert(
                title: name.isEmpty ? "A computer is trying to connect" : "\(name) is trying to connect",
                buttons: ["Accept", "Refuse"]
            )
        }
        return await alert.ask().button == 0
    }
}

extension Data {
    /// Nil if `hex` is not an even number of hexadecimal digits
    init?(hex: String) {
        guard hex.count.isMultiple(of: 2), hex.allSatisfy(\.isHexDigit) else { return nil }
        let digits = Array(hex)
        self = Data(stride(from: 0, to: digits.count, by: 2).compactMap { UInt8(String(digits[$0...($0 + 1)]), radix: 16) })
    }
}
