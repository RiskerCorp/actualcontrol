// SPDX-FileCopyrightText: (C) 2027 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.

import Foundation
import Network

/// Asks a client for its wallpaper (see RemoteMessage)
@MainActor
final class WallpaperRequest {
    private let connection: LineConnection
    private let onEnd: (Wallpaper?) -> Void
    private let timeout = Delay()
    private var isEnded = false

    /// A wallpaper is longer than any other message
    private static let longestLine = 1 << 20

    /// `isTrusted`: whether a computer with that certificate is a client of this
    /// one; `onEnd`: with nil when it sends no wallpaper, as older versions do
    init(
        _ host: String, port: UInt16, identity: TlsIdentity,
        isTrusted: @escaping (_ certificate: Data) -> Bool, onEnd: @escaping (Wallpaper?) -> Void
    ) {
        self.onEnd = onEnd
        connection = LineConnection(
            to: .hostPort(host: NWEndpoint.Host(host), port: NWEndpoint.Port(rawValue: port) ?? .any),
            using: identity.parameters(isServer: false), longestLine: Self.longestLine
        )
        connection.onOpen = { [weak self] in
            guard let self else { return }
            guard let certificate = connection.otherCertificate, isTrusted(certificate) else { return end(nil) }
            connection.send(RemoteMessage(command: RemoteMessage.wallpaper).line)
        }
        connection.onLine = { [weak self] in self?.end(RemoteMessage(line: $0).picture.flatMap(Wallpaper.init(data:))) }
        connection.onClose = { [weak self] _ in self?.end(nil) }
        timeout.start(RemoteMessage.timeout) { [weak self] in self?.end(nil) }
        connection.start()
    }

    private func end(_ wallpaper: Wallpaper?) {
        guard !isEnded else { return }
        isEnded = true
        timeout.stop()
        connection.close()
        onEnd(wallpaper)
    }
}
