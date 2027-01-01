// SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

import dnssd
import Foundation

/// Advertises this computer on the network while active
@MainActor
final class BonjourAdvertiser {
    struct Advertisement: Equatable {
        var name: String
        var port: UInt16
        /// Where this computer takes requests, nil if it doesn't
        var controlPort: UInt16?
        var isClient: Bool
    }

    private var advertisement: Advertisement?
    private var operation: Bonjour.Operation?
    /// Runs after macOS dropped or refused it
    private let retry = Delay()

    /// Does nothing when it advertises just that already
    func start(_ advertisement: Advertisement) {
        guard operation == nil || advertisement != self.advertisement else { return }
        stop()
        self.advertisement = advertisement
        advertise()
    }

    func stop() {
        retry.stop()
        operation = nil
    }

    private func advertise() {
        operation = nil
        guard let advertisement else { return }
        var record: [String: Data] = [:]
        if let port = advertisement.controlPort {
            record[Bonjour.controlPortKey] = Data(String(port).utf8)
        }
        if advertisement.isClient {
            record[Bonjour.roleKey] = Data(Bonjour.clientRole.utf8)
        }
        let text = record.isEmpty ? Data() : NetService.data(fromTXTRecord: record)

        operation = Bonjour.Operation("advertise this computer") { service in
            text.withUnsafeBytes { bytes in
                DNSServiceRegister(
                    &service, 0, UInt32(kDNSServiceInterfaceIndexAny), advertisement.name, Bonjour.serviceType, nil, nil,
                    advertisement.port.bigEndian, UInt16(bytes.count), bytes.baseAddress,
                    { _, _, error, name, _, _, context in
                        guard let context else { return }
                        let advertiser = Unmanaged<BonjourAdvertiser>.fromOpaque(context).takeUnretainedValue()
                        let name = name.map { String(cString: $0) } ?? ""
                        MainActor.assumeIsolated { advertiser.answered(error, name: name) }
                    },
                    Unmanaged.passUnretained(self).toOpaque()
                )
            }
        }
        if operation == nil { tryAgain() }
    }

    /// `error` also comes later, as when Bonjour restarts
    private func answered(_ error: DNSServiceErrorType, name: String) {
        guard error == kDNSServiceErr_NoError else {
            Log.warning("bonjour: advertising failed, error \(error)")
            return tryAgain()
        }
        Log.info("bonjour: advertising this computer as \(name)")
    }

    private func tryAgain() {
        retry.start(5) { [weak self] in self?.advertise() }
    }
}
