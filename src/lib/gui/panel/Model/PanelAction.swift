// SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.

import Foundation

/// What the panel asks Actual Control to do, sent as a name and JSON arguments
enum PanelAction: Sendable {
    case useThisMac
    case setOption(String, Bool)
    case pickServer(address: String)
    case connectClient(address: String)
    /// The code typed for `ConnectRequest.Ask.code`, nil to confirm the others
    case answerConnectClient(code: String?)
    case cancelConnectClient
    case moveComputer(from: GridCell, to: GridCell)
    case setDeadCorner(computer: String, ScreenCorner, Bool)
    case setScrollSpeed(Double)
    case setScreenUnlockPassword(String)
    case removeScreenUnlockPassword
    case restart
    case quit

    var name: String {
        switch self {
        case .useThisMac: "useThisMac"
        case .setOption: "setOption"
        case .pickServer: "pickServer"
        case .connectClient: "connectClient"
        case .answerConnectClient: "answerConnectClient"
        case .cancelConnectClient: "cancelConnectClient"
        case .moveComputer: "moveComputer"
        case .setDeadCorner: "setDeadCorner"
        case .setScrollSpeed: "setScrollSpeed"
        case .setScreenUnlockPassword: "setScreenUnlockPassword"
        case .removeScreenUnlockPassword: "removeScreenUnlockPassword"
        case .restart: "restart"
        case .quit: "quit"
        }
    }

    /// Arguments as a JSON object
    var argumentsJSON: String {
        let arguments: [String: Any] = switch self {
        case .setOption(let key, let value): ["key": key, "value": value]
        case .pickServer(let address), .connectClient(let address): ["address": address]
        case .answerConnectClient(let code): code.map { ["code": $0] } ?? [:]
        case .moveComputer(let from, let to):
            ["fromColumn": from.column, "fromRow": from.row, "toColumn": to.column, "toRow": to.row]
        case .setDeadCorner(let computer, let corner, let value):
            ["computer": computer, "corner": corner.rawValue, "value": value]
        case .setScrollSpeed(let speed): ["value": speed]
        case .setScreenUnlockPassword(let password): ["password": password]
        case .useThisMac, .cancelConnectClient, .removeScreenUnlockPassword, .restart, .quit: [:]
        }
        guard let data = try? JSONSerialization.data(withJSONObject: arguments) else { return "{}" }
        return String(decoding: data, as: UTF8.self)
    }
}
