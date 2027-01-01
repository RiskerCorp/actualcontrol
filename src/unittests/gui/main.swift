// SPDX-FileCopyrightText: (C) 2027 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.

import Foundation

// The tests of the app, in Swift. CTest runs them as one program.

Task { @MainActor in
    for tests in [remoteControlTests, arrangementTests, coreTests, settingsTests, updateTests, wallpaperTests] {
        await tests()
    }
    exit(Test.failures == 0 ? 0 : 1)
}
dispatchMain()
