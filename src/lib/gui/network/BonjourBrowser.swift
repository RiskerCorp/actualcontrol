// SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

import dnssd
import Foundation

/// Keeps a list of the computers with Actual Control on the network
@MainActor
final class BonjourBrowser {
    var onChange: () -> Void = {}

    private var browse: Bonjour.Operation?
    private var entries: [String: Entry] = [:]
    /// Runs after macOS dropped or refused it
    private let retry = Delay()

    /// Sorted by name
    var computers: [FoundComputer] {
        entries.values.filter(\.isResolved).map(\.computer)
            .sorted { $0.name.localizedStandardCompare($1.name) == .orderedAscending }
    }

    func start() {
        guard browse == nil else { return }
        retry.stop()
        browse = Bonjour.Operation("look for other computers") { service in
            DNSServiceBrowse(
                &service, 0, UInt32(kDNSServiceInterfaceIndexAny), Bonjour.serviceType, nil,
                { _, flags, interface, error, name, type, domain, context in
                    guard let context else { return }
                    let browser = Unmanaged<BonjourBrowser>.fromOpaque(context).takeUnretainedValue()
                    guard error == kDNSServiceErr_NoError, let name, let type, let domain else {
                        return MainActor.assumeIsolated { browser.failed(error) }
                    }
                    let service = Service(
                        name: String(cString: name), type: String(cString: type), domain: String(cString: domain),
                        interface: interface
                    )
                    let isFound = flags & UInt32(kDNSServiceFlagsAdd) != 0
                    MainActor.assumeIsolated { isFound ? browser.found(service) : browser.lost(service) }
                },
                Unmanaged.passUnretained(self).toOpaque()
            )
        }
        if browse == nil { tryAgain() }
    }

    /// As when Bonjour restarts: everything starts anew
    private func failed(_ error: DNSServiceErrorType) {
        Log.warning("bonjour: looking for other computers failed, error \(error)")
        browse = nil
        entries = [:]
        onChange()
        tryAgain()
    }

    private func tryAgain() {
        retry.start(5) { [weak self] in self?.start() }
    }

    private func found(_ service: Service) {
        let entry = entries[service.name] ?? Entry(name: service.name) { [weak self] in self?.onChange() }
        entries[service.name] = entry
        entry.interfaces += 1
        entry.resolve(service)
    }

    private func lost(_ service: Service) {
        guard let entry = entries[service.name] else { return }
        entry.interfaces -= 1
        guard entry.interfaces <= 0 else { return }
        entries[service.name] = nil
        if entry.isResolved { onChange() }
    }
}

private struct Service: Sendable {
    var name: String
    var type: String
    var domain: String
    var interface: UInt32
}

/// What is known of one computer
@MainActor
private final class Entry {
    /// A computer can be seen on several network interfaces
    var interfaces = 0
    private(set) var computer: FoundComputer
    private(set) var isResolved = false
    private let onChange: () -> Void
    private var resolving: Bonjour.Operation?
    private var lookup: Bonjour.Operation?

    init(name: String, onChange: @escaping () -> Void) {
        computer = FoundComputer(name: name)
        self.onChange = onChange
    }

    /// Stays open: it answers again when the computer advertises anew under the
    /// same name, e.g. when it becomes a server. Seen on several interfaces, it
    /// may never look lost meanwhile.
    func resolve(_ service: Service) {
        guard resolving == nil else { return }
        resolving = Bonjour.Operation("find \(service.name)") { operation in
            DNSServiceResolve(
                &operation, 0, service.interface, service.name, service.type, service.domain,
                { _, _, interface, error, _, host, port, textLength, text, context in
                    guard let context, error == kDNSServiceErr_NoError, let host else { return }
                    let entry = Unmanaged<Entry>.fromOpaque(context).takeUnretainedValue()
                    let record = UnsafeRawBufferPointer(start: text, count: text == nil ? 0 : Int(textLength))
                    let controlPort = Bonjour.value(Bonjour.controlPortKey, in: record).flatMap(UInt16.init) ?? 0
                    let isClient = Bonjour.value(Bonjour.roleKey, in: record) == Bonjour.clientRole
                    let name = String(cString: host)
                    MainActor.assumeIsolated {
                        entry.resolved(
                            host: name, port: UInt16(bigEndian: port), controlPort: controlPort, isClient: isClient,
                            interface: interface
                        )
                    }
                },
                Unmanaged.passUnretained(self).toOpaque()
            )
        }
    }

    private func resolved(host: String, port: UInt16, controlPort: UInt16, isClient: Bool, interface: UInt32) {
        var computer = computer
        computer.host = host.hasSuffix(".") ? String(host.dropLast()) : host
        computer.port = port
        computer.controlPort = controlPort
        computer.isClient = isClient
        guard !isResolved || computer != self.computer else { return }

        let isOtherHost = computer.host != self.computer.host
        if isOtherHost { computer.addresses = [] }
        self.computer = computer
        isResolved = true
        if isOtherHost || lookup == nil { lookUpAddresses(interface) }
        onChange()
    }

    /// To recognise a server that was chosen by its IP address
    private func lookUpAddresses(_ interface: UInt32) {
        lookup = Bonjour.Operation("find the address of \(computer.host)") { operation in
            DNSServiceGetAddrInfo(
                &operation, 0, interface, DNSServiceProtocol(kDNSServiceProtocol_IPv4), computer.host,
                { _, flags, _, error, _, address, _, context in
                    guard let context, error == kDNSServiceErr_NoError, flags & UInt32(kDNSServiceFlagsAdd) != 0,
                          let address, address.pointee.sa_family == AF_INET else { return }
                    var text = [CChar](repeating: 0, count: Int(NI_MAXHOST))
                    guard getnameinfo(
                        address, socklen_t(MemoryLayout<sockaddr_in>.size), &text, socklen_t(text.count), nil, 0, NI_NUMERICHOST
                    ) == 0 else { return }
                    let found = text.withUnsafeBufferPointer { String(cString: $0.baseAddress!) }
                    let entry = Unmanaged<Entry>.fromOpaque(context).takeUnretainedValue()
                    MainActor.assumeIsolated { entry.found(found) }
                },
                Unmanaged.passUnretained(self).toOpaque()
            )
        }
    }

    private func found(_ address: String) {
        guard !computer.addresses.contains(address) else { return }
        computer.addresses.append(address)
        onChange()
    }
}
