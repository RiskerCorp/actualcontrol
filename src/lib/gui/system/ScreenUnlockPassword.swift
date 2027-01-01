// SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit file added: 2026-11-02 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

import ActualControlBridge
import Foundation
import OpenDirectory
import Security

/// The login password a client types into its lock screen after Touch ID on
/// the server (see deskflow/ScreenUnlock.h). Kept in this Mac's Keychain,
/// readable by Actual Control and actualcontrol-core only, without a prompt.
enum ScreenUnlockPassword {
    struct Failure: Error {
        /// For the user
        let message: String
    }

    private static var query: [CFString: Any] {
        [
            kSecClass: kSecClassGenericPassword,
            kSecAttrService: AppInfo.keychainService,
            kSecAttrAccount: NSUserName(),
        ]
    }

    static var isStored: Bool {
        var query = query
        query[kSecMatchLimit] = kSecMatchLimitOne
        return SecItemCopyMatching(query as CFDictionary, nil) == errSecSuccess
    }

    /// Checks `password` against this Mac's login and stores it
    static func store(_ password: String) throws(Failure) {
        guard !password.isEmpty else { throw Failure(message: "Enter the password of this Mac.") }
        try check(password)

        remove()
        var item = query
        item[kSecAttrLabel] = "Actual Control screen unlock"
        item[kSecAttrDescription] = "typed into the lock screen after Touch ID on the Actual Control server"
        item[kSecValueData] = Data(password.utf8)
        if let access = access() {
            item[kSecAttrAccess] = access
        }
        let status = SecItemAdd(item as CFDictionary, nil)
        guard status == errSecSuccess else {
            let reason = SecCopyErrorMessageString(status, nil) as String? ?? "error \(status)"
            throw Failure(message: "Could not store the password in the Keychain: \(reason)")
        }
    }

    static func remove() {
        SecItemDelete(query as CFDictionary)
    }

    private static func check(_ password: String) throws(Failure) {
        let record: ODRecord
        do {
            let node = try ODNode(session: ODSession.default(), type: ODNodeType(kODNodeTypeAuthentication))
            record = try node.record(withRecordType: kODRecordTypeUsers, name: NSUserName(), attributes: nil)
        } catch {
            throw Failure(message: "Could not check the password: \(error.localizedDescription)")
        }
        do {
            try record.verifyPassword(password)
        } catch {
            throw Failure(message: "This is not the password of \(NSUserName()) on this Mac.")
        }
    }

    /// Actual Control sets the password, actualcontrol-core reads it behind the
    /// lock screen: both are trusted, so neither is asked. The access follows
    /// their signature, so it survives updates signed by the same developer.
    private static func access() -> SecAccess? {
        var trusted: [SecTrustedApplication] = []
        var app: SecTrustedApplication?
        if SecTrustedApplicationCreateFromPath(nil, &app) == errSecSuccess, let app {
            trusted.append(app)
        }
        var core: SecTrustedApplication?
        if let path = Bundle.main.path(forAuxiliaryExecutable: AppInfo.coreName),
           SecTrustedApplicationCreateFromPath(path, &core) == errSecSuccess, let core {
            trusted.append(core)
        }
        var access: SecAccess?
        SecAccessCreate("Actual Control screen unlock" as CFString, trusted as CFArray, &access)
        return access
    }
}
