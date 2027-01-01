// SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Orbit file added: 2026-11-04 by Lucas Magotteaux; see NOTICE.md.
// Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.

import Foundation

/// One line between two computers, when one asks the other to use its keyboard
/// and mouse.
///
/// Every computer takes requests on a TLS port next to the server port, and
/// advertises it with Bonjour. A server connects with its own certificate and
/// asks it to connect; the other computer answers, or asks something back first:
///
///     -> {"command":"connect","name":"MacBook","server":"MacBook.local"}
///     <- {"ask":"code","wrong":0,"share":"..."}    -> {"share":"...","proof":"..."}
///     <- {"proof":"..."}
///     <- {"ask":"leaveServer","server":"Werk"}     -> {"confirm":true}
///     <- {"ask":"stopSharing"}                     -> {"confirm":true}
///     <- {"ok":true}  or  {"ok":false,"error":"..."}
///
/// The computer asked often has no keyboard or mouse of its own, so its user
/// answers everything on the computer that asks. The first time, the computer
/// asked shows a code on its screen, to type there: whoever asks can see that
/// screen. Both prove that they know the code, without sending it (see
/// net/CodeProof.h), and trust each other from then on. Later it knows who asks
/// by its certificate, the one its server uses too.
///
/// A server also asks its clients for their wallpaper, for its panel. Only a
/// server that the client knows gets it, as JPEG:
///
///     -> {"command":"wallpaper"}
///     <- {"picture":"..."}  or  {"ok":false,"error":"..."}
struct RemoteMessage: Codable {
    var command: String?
    var name: String?
    var server: String?
    var ask: String?
    var wrong: Int?
    var share: Data?
    var proof: Data?
    var confirm: Bool?
    var ok: Bool?
    var error: String?
    var picture: Data?

    static let connect = "connect"
    static let wallpaper = "wallpaper"

    /// How long the computer that asks has to answer a message, in seconds
    static let timeout: TimeInterval = 15
    /// How long its user has to type the code, or to confirm
    static let userTimeout: TimeInterval = 120
}

extension RemoteMessage {
    /// Empty when `line` is no message
    init(line: Data) {
        self = (try? JSONDecoder().decode(RemoteMessage.self, from: line)) ?? RemoteMessage()
    }

    var line: Data {
        let encoder = JSONEncoder()
        encoder.outputFormatting = [.sortedKeys, .withoutEscapingSlashes]
        // strings, numbers and booleans: it can't fail
        return (try? encoder.encode(self)) ?? Data()
    }
}

/// How the computer asked stands towards the one that asks
struct RemoteStanding {
    /// It knows who asks
    var isTrusted = false
    /// It is a server itself
    var sharesItsOwn = false
    /// It is connected to another server
    var usesOtherServer = false
    /// What the user confirmed already
    var confirmed: ConnectRequest.Ask?

    /// What to ask next; nil when it can connect
    var nextAsk: ConnectRequest.Ask? {
        // first who asks: a stranger learns nothing about this computer
        guard isTrusted else { return .code }
        let ask: ConnectRequest.Ask? = sharesItsOwn ? .stopSharing : usesOtherServer ? .leaveServer : nil
        return ask == confirmed ? nil : ask
    }
}
