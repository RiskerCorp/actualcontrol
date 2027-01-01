// SPDX-FileCopyrightText: (C) 2025 - 2026 Chris Rizzitello <sithlord48@gmail.com>
// SPDX-FileCopyrightText: (C) 2012 - 2021 Synergy App Ltd
// SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

import ActualControlBridge
import Foundation

/// Where the computers stand around the server, in a grid: the cursor crosses
/// from one to the next
struct ServerArrangement {
    let columns: Int
    let rows: Int
    /// The name of the computer in each place, row by row; empty: none
    private(set) var places: [String]

    /// Where the server goes: the middle of the grid
    private static let serverPlace = 7
    /// Of the places in the settings
    private static let group = "internalConfig/screens"
    /// Corners get this size when the settings give none
    private static let cornerSize = 50

    init(columns: Int, rows: Int, places: [String] = []) {
        self.columns = columns
        self.rows = rows
        let free = Array(repeating: "", count: max(0, columns * rows - places.count))
        self.places = Array((places + free).prefix(columns * rows))
    }

    /// The one in the settings
    init() {
        self.init(
            columns: SettingsFile.integer(.gridColumns),
            rows: SettingsFile.integer(.gridRows),
            places: (0..<max(0, SettingsFile.integer(forKey: "\(Self.group)/size"))).map {
                SettingsFile.string(forKey: "\(Self.group)/\($0 + 1)/name")
            }
        )
    }

    func save() {
        var values: [String: Any] = ["size": places.count]
        for (place, name) in places.enumerated() { values["\(place + 1)/name"] = name }
        SettingsFile.replaceGroup(Self.group, with: values)
        for name in places where !name.isEmpty {
            // the server knows the computers that have one
            SettingsFile.setString(name, forKey: Self.key("name", of: name))
        }
    }

    var isFull: Bool { !places.contains("") }

    func contains(_ computer: String) -> Bool {
        !computer.isEmpty && places.contains(computer)
    }

    /// Places the server if it is not there yet, so the arrangement shows it
    /// before any client connects. Returns true when it was added.
    mutating func placeServer(_ server: String) -> Bool {
        guard !server.isEmpty, !contains(server), places.indices.contains(Self.serverPlace),
              places[Self.serverPlace].isEmpty else { return false }
        places[Self.serverPlace] = server
        return true
    }

    /// Places a new client as close to the server as it can
    mutating func add(_ client: String, nextTo server: String) {
        _ = placeServer(server)
        // left and right first, then above and below, then the corners
        let directions = [(-1, 0), (1, 0), (0, -1), (0, 1), (-1, -1), (1, -1), (1, 1), (-1, 1)]
        let around = places.firstIndex(of: server).map { place in
            directions.compactMap { neighbour(of: place, $0.0, $0.1) }
        }
        if let place = ((around ?? []) + Array(places.indices)).first(where: { places[$0].isEmpty }) {
            places[place] = client
        }
    }

    /// Moves the computer at `from` to `to`, and the computer there back.
    /// Returns false if one of them is not in the grid.
    mutating func move(from: GridCell, to: GridCell) -> Bool {
        guard let from = index(of: from), let to = index(of: to), from != to else { return false }
        places.swapAt(from, to)
        return true
    }

    private func index(of cell: GridCell) -> Int? {
        guard 0..<columns ~= cell.column, 0..<rows ~= cell.row else { return nil }
        return cell.row * columns + cell.column
    }

    private func neighbour(of place: Int, _ right: Int, _ down: Int) -> Int? {
        index(of: GridCell(column: place % columns + right, row: place / columns + down))
    }

    /// The configuration file the server reads
    func configuration(hotkeys: String) -> String {
        var text = "section: links\n"
        for (place, name) in places.enumerated() where !name.isEmpty {
            text += "\t\(name):\n"
            for (direction, right, down) in [("right", 1, 0), ("left", -1, 0), ("up", 0, -1), ("down", 0, 1)] {
                if let other = neighbour(of: place, right, down), !places[other].isEmpty {
                    text += "\t\t\(direction) = \(places[other])\n"
                }
            }
        }
        return text + "end\n\nsection: options\n\(hotkeys)end\n\n"
    }
}

/// Dead corners: the cursor stays on the computer there, instead of crossing
/// to another
extension ServerArrangement {
    private static func key(_ name: String, of computer: String) -> String {
        "computer_\(computer)/\(name)"
    }

    private static func key(_ corner: ScreenCorner, of computer: String) -> String {
        let name = switch corner {
        case .topLeft: "switchCornerTopLeft"
        case .topRight: "switchCornerTopRight"
        case .bottomLeft: "switchCornerBottomLeft"
        case .bottomRight: "switchCornerBottomRight"
        }
        return key(name, of: computer)
    }

    static func deadCorners(of computer: String) -> Set<ScreenCorner> {
        guard SettingsFile.integer(forKey: key("switchCornerSize", of: computer)) > 0 else { return [] }
        return Set(ScreenCorner.allCases.filter { SettingsFile.bool(forKey: key($0, of: computer)) })
    }

    /// Returns false if there is no such computer
    func setDeadCorner(_ corner: ScreenCorner, of computer: String, _ isDead: Bool) -> Bool {
        guard contains(computer) else { return false }
        if isDead, SettingsFile.integer(forKey: Self.key("switchCornerSize", of: computer)) <= 0 {
            // corners that were set without a size did nothing: they stay that way
            for corner in ScreenCorner.allCases {
                SettingsFile.setBool(false, forKey: Self.key(corner, of: computer))
            }
            SettingsFile.setInteger(Self.cornerSize, forKey: Self.key("switchCornerSize", of: computer))
        }
        SettingsFile.setBool(isDead, forKey: Self.key(corner, of: computer))
        return true
    }
}
