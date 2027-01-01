// SPDX-FileCopyrightText: (C) 2027 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.

import Foundation
import Security

/// Up to version 1.5.1 a client could keep the login password of its Mac in the
/// Keychain, to unlock it with Touch ID on the server. Nothing uses it any more,
/// so it must not stay behind.
enum StoredPassword {
    static func remove() {
        let query: [CFString: Any] = [
            kSecClass: kSecClassGenericPassword,
            kSecAttrService: "Actual Control screen unlock",
            kSecAttrAccount: NSUserName(),
            kSecReturnRef: true,
        ]
        var item: CFTypeRef?
        guard SecItemCopyMatching(query as CFDictionary, &item) == errSecSuccess, let item else { return }
        // SecItemDelete refuses this once the app was moved to another folder
        let status = SecKeychainItemDelete(item as! SecKeychainItem)
        if status == errSecSuccess {
            Log.info("removed the login password that an earlier version kept")
        } else {
            Log.warning("could not remove the login password that an earlier version kept: error \(status)")
        }
    }
}
