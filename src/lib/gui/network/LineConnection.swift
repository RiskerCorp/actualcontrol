// SPDX-FileCopyrightText: (C) 2027 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.

import Foundation
import Network

/// A connection that carries lines of text
@MainActor
final class LineConnection {
    var onOpen: () -> Void = {}
    var onLine: (Data) -> Void = { _ in }
    /// It failed or the other side closed it, with the reason for the user; not
    /// called after `close()` or `finish(with:)`
    var onClose: (String) -> Void = { _ in }

    private let connection: NWConnection
    private var received = Data()
    private(set) var isOpen = false
    private var isClosed = false

    /// Longer ones are not for us
    private let longestLine: Int

    init(_ connection: NWConnection, longestLine: Int = 4096) {
        self.connection = connection
        self.longestLine = longestLine
    }

    convenience init(to endpoint: NWEndpoint, using parameters: NWParameters, longestLine: Int = 4096) {
        self.init(NWConnection(to: endpoint, using: parameters), longestLine: longestLine)
    }

    /// Set `onOpen` and the others first
    func start() {
        connection.stateUpdateHandler = { [weak self] state in
            MainActor.assumeIsolated { self?.changed(to: state) }
        }
        connection.start(queue: .main)
    }

    func send(_ line: Data) {
        guard !isClosed else { return }
        connection.send(content: line + [UInt8(ascii: "\n")], completion: .idempotent)
    }

    /// Sends `line` as the last one and closes the connection
    func finish(with line: Data) {
        guard !isClosed else { return }
        isClosed = true
        // the connection is kept until the line is on its way
        connection.send(
            content: line + [UInt8(ascii: "\n")], contentContext: .finalMessage, isComplete: true,
            completion: .contentProcessed { [connection] _ in connection.cancel() }
        )
    }

    func close() {
        isClosed = true
        connection.cancel()
    }

    /// The address of the other side, without its port
    var otherAddress: String {
        guard case .hostPort(let host, _) = connection.currentPath?.remoteEndpoint ?? connection.endpoint else { return "" }
        let address = switch host {
        case .ipv4(let address): "\(address)"
        case .ipv6(let address): address.asIPv4.map { "\($0)" } ?? "\(address)"
        default: "\(host)"
        }
        // without the network interface after it
        return String(address.prefix { $0 != "%" })
    }

    /// SHA-256 of the certificate of the other side, once open
    var otherCertificate: Data? {
        (connection.metadata(definition: NWProtocolTLS.definition) as? NWProtocolTLS.Metadata)
            .flatMap(TlsIdentity.digestOfPeer)
    }

    private func changed(to state: NWConnection.State) {
        switch state {
        case .ready:
            isOpen = true
            onOpen()
            receive()
        // waiting: it can't connect now and would try again by itself
        case .failed(let error), .waiting(let error):
            closed(error.reason)
        default:
            break
        }
    }

    private func receive() {
        guard !isClosed else { return }
        connection.receive(minimumIncompleteLength: 1, maximumLength: longestLine) { [weak self] data, _, isEnd, error in
            MainActor.assumeIsolated { self?.received(data, isEnd: isEnd, error: error) }
        }
    }

    private func received(_ data: Data?, isEnd: Bool, error: NWError?) {
        received.append(data ?? Data())
        while !isClosed, let end = received.firstIndex(of: UInt8(ascii: "\n")) {
            let line = Data(received[..<end])
            received = Data(received[(end + 1)...])
            onLine(line)
        }
        if isEnd || error != nil || received.count > longestLine {
            closed(error?.reason ?? "The other side closed the connection")
        } else {
            receive()
        }
    }

    private func closed(_ reason: String) {
        guard !isClosed else { return }
        close()
        onClose(reason)
    }
}

extension NWError {
    /// For the user
    var reason: String {
        switch self {
        case .posix(let code): String(cString: strerror(code.rawValue))
        case .tls(let status): SecCopyErrorMessageString(status, nil) as String? ?? "\(self)"
        default: "\(self)"
        }
    }
}
