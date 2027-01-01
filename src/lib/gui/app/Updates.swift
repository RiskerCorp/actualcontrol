// SPDX-FileCopyrightText: (C) 2027 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.

import Foundation
import Sparkle

/// Finds new versions with Sparkle and installs them, without a question: this
/// Mac may have no mouse to answer with
@MainActor
final class Updates: NSObject {
    /// Only a release knows the key that new versions are signed with: see
    /// docs/dev/dmg.md
    static var isInThisBuild: Bool {
        let key = Bundle.main.object(forInfoDictionaryKey: "SUPublicEDKey") as? String
        return key?.isEmpty == false
    }

    /// `options` changed
    var onChange: () -> Void = {}
    let whenUnused = WhenUnused()

    private lazy var sparkle = SPUStandardUpdaterController(
        startingUpdater: false, updaterDelegate: self, userDriverDelegate: nil
    )
    /// A version that is downloaded
    private var ready: (version: String, install: () -> Void)?

    func start() {
        sparkle.startUpdater()
        onChange()
    }

    var options: UpdateOptions {
        UpdateOptions(
            isAutomatic: isAutomatic, lastCheck: sparkle.updater.lastUpdateCheckDate, readyVersion: ready?.version
        )
    }

    /// Kept by Sparkle
    var isAutomatic: Bool {
        get { sparkle.updater.automaticallyDownloadsUpdates }
        set {
            sparkle.updater.automaticallyChecksForUpdates = newValue
            sparkle.updater.automaticallyDownloadsUpdates = newValue
            installWhenUnused()
            onChange()
        }
    }

    /// Installs the version that is ready, or looks for one and shows the result
    func updateNow() {
        if let ready { ready.install() } else { sparkle.updater.checkForUpdates() }
    }

    private func installWhenUnused() {
        whenUnused.stop()
        guard let ready, isAutomatic else { return }
        whenUnused.start {
            Log.info("restarting for version \(ready.version)")
            ready.install()
        }
    }
}

extension Updates: @MainActor SPUUpdaterDelegate {
    func updater(
        _: SPUUpdater, willInstallUpdateOnQuit item: SUAppcastItem,
        immediateInstallationBlock install: @escaping () -> Void
    ) -> Bool {
        Log.info("version \(item.displayVersionString) is ready")
        ready = (item.displayVersionString, install)
        installWhenUnused()
        onChange()
        return true
    }

    func updater(_: SPUUpdater, didFinishUpdateCycleFor _: SPUUpdateCheck, error: (any Error)?) {
        // also when there is nothing new
        if let error { Log.info("no update: \(error.localizedDescription)") }
        onChange()
    }
}
