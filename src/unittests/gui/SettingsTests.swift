// SPDX-FileCopyrightText: (C) 2027 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.

import ActualControlBridge
@testable import ActualControlApp
import Foundation

@MainActor
func settingsTests() async {
    await Test("the core knows every setting of the app") {
        for setting in Setting.allCases where !SettingsFile.isKnown(setting.rawValue) {
            Test.fail("\(setting.rawValue) is no setting")
        }
    }

    await Test("the server the user chose is found") {
        let mac = FoundComputer(name: "Mini", host: "mac-mini.local", port: 24801, addresses: ["10.0.0.7"])
        for address in ["mac-mini.local", "MAC-MINI.local:24801", "mini", "Mini.local", "10.0.0.7", "10.0.0.7:24800"] {
            if !mac.matches(address) { Test.fail("\(address) is Mini too") }
        }
        for address in ["", "mac", "10.0.0.70", "fe80::1:2"] where mac.matches(address) {
            Test.fail("\(address) is not Mini")
        }
        expect(mac.address, "mac-mini.local:24801")
    }

    await Test("cleared settings stay cleared") {
        // an empty folder stays: without it the next start takes over Orbit's settings
        SettingsFile.set(.serverAddress, "mini.local")
        let folder = SettingsFile.folder
        SettingsFile.clear()
        expect(SettingsFile.string(.serverAddress), "")
        expect(try? FileManager.default.contentsOfDirectory(atPath: folder), [])
    }
}
