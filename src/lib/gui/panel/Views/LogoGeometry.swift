// SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.

import SwiftUI

/// The Actual Control logo's shapes: a mouse pointer that leaves a screen. The
/// mark spans 2...18 on both axes, y pointing down. The shapes are the Nucleo
/// icon "square-pointer", Copyright (c) Nucleo, https://nucleoapp.com/license
enum LogoGeometry {
    static let origin: CGFloat = 2
    static let size: CGFloat = 16
    /// How far the pointer moves out of the screen, on both axes
    static let travel: CGFloat = 1.5
    /// The pointer moves out and back in this time
    static let secondsPerMove = 2.4

    static let screen = Path { path in
        path.move(to: .init(x: 7.656, y: 10.957))
        path.addCurve(to: .init(x: 8.256, y: 8.252), control1: .init(x: 7.311, y: 10.001), control2: .init(x: 7.54, y: 8.966))
        path.addCurve(to: .init(x: 10.069, y: 7.5), control1: .init(x: 8.745, y: 7.766), control2: .init(x: 9.388, y: 7.5))
        path.addCurve(to: .init(x: 10.948, y: 7.654), control1: .init(x: 10.368, y: 7.5), control2: .init(x: 10.664, y: 7.552))
        path.addLine(to: .init(x: 16, y: 9.499))
        path.addLine(to: .init(x: 16, y: 4.75))
        path.addCurve(to: .init(x: 13.25, y: 2), control1: .init(x: 16, y: 3.233), control2: .init(x: 14.767, y: 2))
        path.addLine(to: .init(x: 4.75, y: 2))
        path.addCurve(to: .init(x: 2, y: 4.75), control1: .init(x: 3.234, y: 2), control2: .init(x: 2, y: 3.233))
        path.addLine(to: .init(x: 2, y: 13.25))
        path.addCurve(to: .init(x: 4.75, y: 16), control1: .init(x: 2, y: 14.767), control2: .init(x: 3.234, y: 16))
        path.addLine(to: .init(x: 9.5, y: 16))
        path.addLine(to: .init(x: 7.656, y: 10.957))
        path.closeSubpath()
    }

    static let pointer = Path { path in
        path.move(to: .init(x: 17.296, y: 11.569))
        path.addLine(to: .init(x: 10.441, y: 9.065))
        path.addCurve(to: .init(x: 9.316, y: 9.313), control1: .init(x: 10.043, y: 8.922), control2: .init(x: 9.614, y: 9.017))
        path.addCurve(to: .init(x: 9.066, y: 10.441), control1: .init(x: 9.017, y: 9.612), control2: .init(x: 8.921, y: 10.043))
        path.addLine(to: .init(x: 11.57, y: 17.295))
        path.addCurve(to: .init(x: 12.577, y: 18), control1: .init(x: 11.725, y: 17.719), control2: .init(x: 12.128, y: 18))
        path.addCurve(to: .init(x: 12.599, y: 18), control1: .init(x: 12.585, y: 18), control2: .init(x: 12.592, y: 18))
        path.addCurve(to: .init(x: 13.599, y: 17.254), control1: .init(x: 13.058, y: 17.991), control2: .init(x: 13.459, y: 17.691))
        path.addLine(to: .init(x: 14.485, y: 14.486))
        path.addLine(to: .init(x: 17.256, y: 13.598))
        path.addCurve(to: .init(x: 18, y: 12.599), control1: .init(x: 17.691, y: 13.459), control2: .init(x: 17.99, y: 13.057))
        path.addCurve(to: .init(x: 17.296, y: 11.569), control1: .init(x: 18.01, y: 12.141), control2: .init(x: 17.727, y: 11.728))
        path.closeSubpath()
    }
}
