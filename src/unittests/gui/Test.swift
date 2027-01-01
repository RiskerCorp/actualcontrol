// SPDX-FileCopyrightText: (C) 2027 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.

import Foundation

/// One test: it fails when something in it is not as expected
@MainActor
struct Test {
    static var failures = 0

    @discardableResult
    init(_ name: String, _ body: () async throws -> Void) async {
        let before = Self.failures
        do {
            try await body()
        } catch {
            Self.fail("\(error)")
        }
        print(Self.failures == before ? "pass" : "FAIL", name)
    }

    static func fail(_ what: String, line: Int = #line, file: String = #fileID) {
        failures += 1
        print("  \(file):\(line): \(what)")
    }
}

@MainActor
func expect<T: Equatable>(_ value: T, _ expected: T, line: Int = #line, file: String = #fileID) {
    if value != expected { Test.fail("\(value) instead of \(expected)", line: line, file: file) }
}

/// Goes on once `condition` is true; the test fails when that takes too long
@MainActor
func until(_ what: String, line: Int = #line, file: String = #fileID, _ condition: () -> Bool) async throws {
    for _ in 0..<1000 {
        if condition() { return }
        try await Task.sleep(for: .milliseconds(5))
    }
    Test.fail("waited in vain until \(what)", line: line, file: file)
    throw CancellationError()
}

/// A folder of this test run, which goes with it
let testFolder = URL(fileURLWithPath: ProcessInfo.processInfo.environment["XDG_CONFIG_HOME"]!)
