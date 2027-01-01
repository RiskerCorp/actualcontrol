// SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

import dnssd
import Foundation

/// The Bonjour service of Actual Control. Every computer that runs it
/// advertises one, named after the computer: a server for clients to find it, any
/// other computer so that a server can ask it to connect (see RemoteRequest).
/// (Network.framework finds services too, but keeps their host names to itself.)
enum Bonjour {
    static let serviceType = "_actualcontrol._tcp"

    /// In the TXT record: the port the computer takes requests on
    static let controlPortKey = "control"
    /// In the TXT record: "client" for a computer that is not a server
    static let roleKey = "role"
    static let clientRole = "client"

    /// What is under `key` in the TXT record of another computer, which may hold
    /// anything: NetService.dictionary(fromTXTRecord:) crashes on a key without "="
    static func value(_ key: String, in record: UnsafeRawBufferPointer) -> String? {
        var length: UInt8 = 0
        guard let value = TXTRecordGetValuePtr(UInt16(record.count), record.baseAddress, key, &length) else { return nil }
        return String(decoding: UnsafeRawBufferPointer(start: value, count: Int(length)), as: UTF8.self)
    }

    /// One operation of macOS, which answers on the main thread until this goes
    @MainActor
    final class Operation {
        private let service: DNSServiceRef

        /// Returns nil, with a warning that it could not do `what`, when macOS refuses it
        init?(_ what: String, _ start: (inout DNSServiceRef?) -> DNSServiceErrorType) {
            var service: DNSServiceRef?
            var error = start(&service)
            if error == kDNSServiceErr_NoError, let service {
                error = DNSServiceSetDispatchQueue(service, .main)
                if error != kDNSServiceErr_NoError { DNSServiceRefDeallocate(service) }
            }
            guard error == kDNSServiceErr_NoError, let service else {
                Log.warning("bonjour: could not \(what), error \(error)")
                return nil
            }
            self.service = service
        }

        isolated deinit {
            DNSServiceRefDeallocate(service)
        }
    }
}
