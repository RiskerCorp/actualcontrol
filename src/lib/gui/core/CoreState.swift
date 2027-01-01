// SPDX-FileCopyrightText: (C) 2025 - 2026 Chris Rizzitello <sithlord48@gmail.com>
// SPDX-FileCopyrightText: (C) 2024 - 2025 Synergy App Ltd
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

/// Of the process the core runs in
enum ProcessState {
    case starting
    case started
    case stopping
    case stopped
    case retryPending
}

/// Of the core itself, by the names it sends
enum ConnectionState: String {
    case disconnected = "Disconnected"
    case connecting = "Connecting"
    case connected = "Connected"
    case listening = "Listening"
}
