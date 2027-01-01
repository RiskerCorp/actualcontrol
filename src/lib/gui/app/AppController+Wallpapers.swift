// SPDX-FileCopyrightText: (C) 2027 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.

import ActualControlBridge
import Foundation

/// The server's panel shows each Mac with its wallpaper
extension AppController {
    /// Server: takes them again, or only those it doesn't have
    func updateWallpapers(onlyMissing: Bool = false) {
        guard core.mode == .server else { return }
        let ownName = SettingsFile.computerName
        if !onlyMissing || wallpapers[ownName] == nil {
            Task { setWallpaper(await .ofThisMac(), of: ownName) }
        }
        for name in connectedClients where !onlyMissing || wallpapers[name] == nil {
            askWallpaper(of: name)
        }
    }

    private func askWallpaper(of client: String) {
        // one that can't be asked now keeps the one it has
        guard wallpaperRequests[client] == nil,
              let computer = otherComputers.first(where: { $0.name.isSameName(as: client) }), computer.controlPort != 0,
              let identity = TlsIdentity.current() else { return }
        wallpaperRequests[client] = WallpaperRequest(
            computer.addresses.first ?? computer.host, port: computer.controlPort, identity: identity,
            isTrusted: { TrustedComputers.file(SettingsFile.trustedClientsFile, contains: $0) },
            onEnd: { [unowned self] wallpaper in
                wallpaperRequests[client] = nil
                Log.debug("\(client) sent \(wallpaper == nil ? "no" : "its") wallpaper")
                setWallpaper(wallpaper, of: client)
            }
        )
    }

    private func setWallpaper(_ wallpaper: Wallpaper?, of computer: String) {
        guard wallpapers[computer] != wallpaper else { return }
        wallpapers[computer] = wallpaper
        updatePanel()
    }

    /// Client: only its server gets to see it
    func wallpaper(for certificate: Data) async -> Data? {
        guard TrustedComputers.file(SettingsFile.trustedServersFile, contains: certificate) else { return nil }
        return await Wallpaper.ofThisMac()?.data
    }
}
