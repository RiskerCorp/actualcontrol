// SPDX-FileCopyrightText: (C) 2027 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.

import Foundation

/// How the app gets new versions, and what it found
struct UpdateOptions: Equatable, Sendable {
    /// It looks for them every day and installs them without a question
    var isAutomatic = true
    var lastCheck: Date?
    /// Downloaded, and waits until no one uses this Mac
    var readyVersion: String?
}
