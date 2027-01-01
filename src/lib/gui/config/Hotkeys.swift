// SPDX-FileCopyrightText: (C) 2025 - 2026 Chris Rizzitello <sithlord48@gmail.com>
// SPDX-FileCopyrightText: (C) 2012 - 2021 Synergy App Ltd
// SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

import ActualControlBridge

/// The hotkeys of the server. They were made in a window that is gone; those
/// in the settings still work.
enum Hotkeys {
    /// As lines of the configuration file the server reads
    static var lines: String {
        array("internalConfig/hotkeys").compactMap { hotkey in
            let actions = array(hotkey + "actions").compactMap(action)
            guard !actions.isEmpty else { return nil }
            let keys = Keys(under: hotkey)
            return "\t\(keys.isMouseButton ? "mousebutton" : "keystroke")(\(keys.text)) = \(actions.joined(separator: ", "))\n"
        }.joined()
    }

    /// The parts of an array in the settings, as the start of their keys
    private static func array(_ name: String) -> [String] {
        (0..<max(0, SettingsFile.integer(forKey: name + "/size"))).map { "\(name)/\($0 + 1)/" }
    }

    private static func action(_ key: String) -> String? {
        func choice(_ name: String, _ choices: [String]) -> String? {
            let number = SettingsFile.integer(forKey: key + name)
            return choices.indices.contains(number) ? choices[number] : nil
        }
        let types = [
            "keyDown", "keyUp", "keystroke", "switchToScreen", "switchInDirection", "switchToNextScreen",
            "lockCursorToScreen", "restartServer", "mouseDown", "mouseUp", "mousebutton",
        ]
        guard let type = choice("type", types) else { return nil }
        switch type {
        case "keyDown", "keyUp", "keystroke":
            let keys = Keys(under: key)
            if keys.isMouseButton { return "\(type)(\(keys.text))" }
            let computers = SettingsFile.bool(forKey: key + "hasScreens")
                ? array(key + "typeScreenNames").map { SettingsFile.string(forKey: $0 + "typeScreenName") } : []
            return "\(type)(\(keys.text),\(computers.isEmpty ? "*" : computers.joined(separator: ":")))"
        case "switchToScreen":
            return "\(type)(\(SettingsFile.string(forKey: key + "switchScreenName")))"
        case "switchInDirection":
            return choice("switchInDirection", ["left", "right", "up", "down"]).map { "\(type)(\($0))" }
        case "lockCursorToScreen":
            return choice("lockCursorToScreen", ["toggle", "on", "off"]).map { "\(type)(\($0))" }
        default:
            return type
        }
    }

    /// Keys pressed together, or a mouse button: numbers of Qt, which the app
    /// was made with until January 2027
    struct Keys {
        let codes: [Int]

        init(codes: [Int]) {
            self.codes = codes
        }

        fileprivate init(under key: String) {
            codes = array(key + "keys").map { SettingsFile.integer(forKey: $0 + "key") }
        }

        var isMouseButton: Bool { codes.last.map { $0 < 0x20 } ?? false }
        var text: String { codes.map(Self.name).joined(separator: "+") }

        private static func name(_ code: Int) -> String {
            if code == 0 { return "" }
            if code < 0x20 { return [1: "1", 2: "2", 4: "3"][code] ?? "4" }
            for (bit, modifier) in [(25, "Shift"), (26, "Control"), (27, "Alt"), (28, "Meta")]
            where code & 1 << bit != 0 {
                return modifier
            }
            let key = code & ~(1 << 29) // of the number pad
            if let name = names[key] { return name }
            if 0x0100_0030...0x0100_0052 ~= key { return "F\(key - 0x0100_0030 + 1)" }
            guard key < 0x10000, let character = Unicode.Scalar(key) else { return "" }
            let lower = character.properties.lowercaseMapping
            if key < 0x80 { return lower }
            let hex = String(lower.unicodeScalars.first!.value, radix: 16)
            return "\\u" + String(repeating: "0", count: max(0, 4 - hex.count)) + hex
        }

        private static let names: [Int: String] = [
            0x20: "Space", 0x2b: "Plus", 0x2c: "Comma", 0x3b: "Semicolon",
            0x0100_0000: "Escape", 0x0100_0001: "Tab", 0x0100_0002: "LeftTab", 0x0100_0003: "BackSpace",
            0x0100_0004: "Return", 0x0100_0005: "KP_Enter", 0x0100_0006: "Insert", 0x0100_0007: "Delete",
            0x0100_0008: "Pause", 0x0100_0009: "Print", 0x0100_000a: "SysReq", 0x0100_000b: "Clear",
            0x0100_0010: "Home", 0x0100_0011: "End", 0x0100_0012: "Left", 0x0100_0013: "Up",
            0x0100_0014: "Right", 0x0100_0015: "Down", 0x0100_0016: "PageUp", 0x0100_0017: "PageDown",
            0x0100_0024: "CapsLock", 0x0100_0025: "NumLock", 0x0100_0026: "ScrollLock",
            0x0100_0055: "Menu", 0x0100_0058: "Help",
            0x0100_0061: "WWWBack", 0x0100_0062: "WWWForward", 0x0100_0063: "WWWStop", 0x0100_0064: "WWWRefresh",
            0x0100_0070: "AudioDown", 0x0100_0071: "AudioMute", 0x0100_0072: "AudioUp",
            0x0100_0080: "AudioPlay", 0x0100_0081: "AudioStop", 0x0100_0082: "AudioPrev", 0x0100_0083: "AudioNext",
            0x0100_0090: "WWWHome", 0x0100_0091: "WWWFavorites", 0x0100_0092: "WWWSearch", 0x0100_0093: "Sleep",
            0x0100_00a0: "AppMail", 0x0100_00a1: "AppMedia", 0x0100_00a2: "AppUser1", 0x0100_00a3: "AppUser2",
            0x0101_0000: "Select",
        ]
    }
}
