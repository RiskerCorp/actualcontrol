// SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

/// What the panel asks Actual Control to do
enum PanelAction: Sendable {
    case useThisMac
    case setOption(Setting, Bool)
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
    case setAutomaticUpdates(Bool)
    /// Installs the version that is ready, or looks for one
    case updateNow
    case restart
    case quit
}
