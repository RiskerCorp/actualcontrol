// SPDX-FileCopyrightText: (C) 2026 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.

/// A corner of a computer's screen
enum ScreenCorner: CaseIterable, Sendable {
    case topLeft, topRight, bottomLeft, bottomRight
}
