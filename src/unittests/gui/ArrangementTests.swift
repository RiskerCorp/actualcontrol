// SPDX-FileCopyrightText: (C) 2027 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.

import ActualControlBridge
@testable import ActualControlApp
import Foundation

@MainActor
func arrangementTests() async {
    await Test("new clients go around the server") {
        var arrangement = ServerArrangement(columns: 5, rows: 3)
        for client in ["a", "b", "c", "d"] {
            arrangement.add(client, nextTo: "server")
        }
        expect(arrangement.places, [
            "", "", "c", "", "",
            "", "a", "server", "b", "",
            "", "", "d", "", "",
        ])
    }

    await Test("the server's configuration file") {
        // as the core reads it: see server/config/ConfigRead.cpp
        let arrangement = ServerArrangement(columns: 2, rows: 2, places: ["mini", "book", "", "studio"])
        expect(arrangement.configuration(hotkeys: "\tkeystroke(a) = lockCursorToComputer(on)\n"), """
        section: links
        \tmini:
        \t\tright = book
        \tbook:
        \t\tleft = mini
        \t\tdown = studio
        \tstudio:
        \t\tup = book
        end

        section: options
        \tkeystroke(a) = lockCursorToComputer(on)
        end


        """)
    }

    await Test("hotkeys in the configuration file") {
        // as the window of older versions left them in the settings
        let hotkey = "internalConfig/hotkeys/1"
        for (key, number) in [
            "internalConfig/hotkeys/size": 1, "\(hotkey)/keys/size": 3, "\(hotkey)/keys/1/key": 0x0400_0000,
            "\(hotkey)/keys/2/key": 0x0200_0000, "\(hotkey)/keys/3/key": 0x2b, "\(hotkey)/actions/size": 2,
            "\(hotkey)/actions/1/type": 4, "\(hotkey)/actions/1/switchInDirection": 1,
            "\(hotkey)/actions/2/type": 2, "\(hotkey)/actions/2/keys/size": 1,
            "\(hotkey)/actions/2/keys/1/key": 0x0100_0031,
        ] {
            SettingsFile.setInteger(number, forKey: key)
        }
        expect(Hotkeys.lines, "\tkeystroke(Control+Shift+Plus) = switchInDirection(right), keystroke(F2,*)\n")
        SettingsFile.replaceGroup("internalConfig/hotkeys", with: [:])
        expect(Hotkeys.lines, "")
    }

    await Test("moving a computer") {
        var arrangement = ServerArrangement(columns: 2, rows: 1, places: ["mini", "book"])
        expect(arrangement.move(from: GridCell(column: 0, row: 0), to: GridCell(column: 1, row: 0)), true)
        expect(arrangement.places, ["book", "mini"])
        expect(arrangement.move(from: GridCell(column: 0, row: 0), to: GridCell(column: 2, row: 0)), false)
    }

    await Test("the arrangement is saved") {
        var arrangement = ServerArrangement()
        arrangement.add("mini", nextTo: "book")
        arrangement.save()
        expect(ServerArrangement().places, arrangement.places)
    }

    await Test("dead corners") {
        let size = "computer_mac/switchCornerSize"
        let arrangement = ServerArrangement(columns: 1, rows: 1, places: ["mac"])
        // on, but without a size: it does nothing
        SettingsFile.setBool(true, forKey: "computer_mac/switchCornerTopLeft")
        SettingsFile.setInteger(0, forKey: size)
        expect(ServerArrangement.deadCorners(of: "mac"), [])

        expect(arrangement.setDeadCorner(.bottomRight, of: "mac", true), true)
        // the other must not start to work along with it
        expect(ServerArrangement.deadCorners(of: "mac"), [.bottomRight])
        expect(SettingsFile.integer(forKey: size) > 0, true)

        // a size set in the settings file stays
        SettingsFile.setInteger(80, forKey: size)
        _ = arrangement.setDeadCorner(.topRight, of: "mac", true)
        expect(SettingsFile.integer(forKey: size), 80)
        _ = arrangement.setDeadCorner(.bottomRight, of: "mac", false)
        expect(ServerArrangement.deadCorners(of: "mac"), [.topRight])
    }
}
