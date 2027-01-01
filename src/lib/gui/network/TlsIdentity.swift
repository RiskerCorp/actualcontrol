// SPDX-FileCopyrightText: (C) 2027 A. Ichou
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
// Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.

import ActualControlBridge
import CryptoKit
import Foundation
import Network
import Security

/// The certificate of this computer with its key, which the core uses too:
/// other computers know this one by it
struct TlsIdentity {
    /// SHA-256 of the certificate
    let digest: Data
    /// Of the key, in bits
    let keySize: Int
    private let identity: sec_identity_t

    /// Reads the certificate and key in the file at `path`; nil if it has none
    /// that work
    init?(path: String) {
        guard let pem = try? String(contentsOfFile: path, encoding: .utf8),
              let data = Self.part("CERTIFICATE", of: pem),
              let certificate = SecCertificateCreateWithData(nil, data as CFData),
              let key = Self.key(in: pem),
              let pair = SecIdentityCreate(nil, certificate, key),
              let identity = sec_identity_create(pair) else {
            Log.debug("no certificate and key in \(path)")
            return nil
        }
        digest = Self.digest(of: certificate)
        keySize = SecKeyGetBlockSize(key) * 8
        self.identity = identity
    }

    /// The one in the settings; made first when there is none
    static func current() -> TlsIdentity? {
        let path = SettingsFile.string(.certificate)
        if let identity = TlsIdentity(path: path) { return identity }
        // other computers trust the one that is there, also when it can't be used here
        guard !FileManager.default.fileExists(atPath: path) else {
            Log.warning("could not use the certificate in \(path)")
            return nil
        }
        return create() ? TlsIdentity(path: path) : nil
    }

    static let smallestKey = 2048

    /// Other computers have to trust this one again after it
    static func create() -> Bool {
        let bits = max(smallestKey, SettingsFile.integer(.keySize))
        do {
            try CertificateFile.create(
                atPath: SettingsFile.string(.certificate), bits: bits, name: SettingsFile.computerName
            )
        } catch {
            Log.error("could not make a certificate: \(error.localizedDescription)")
            return false
        }
        Log.debug("made a certificate")
        return true
    }

    /// Connections with this certificate. Any certificate of the other side is
    /// fine here: whoever uses the connection checks it.
    func parameters(isServer: Bool) -> NWParameters {
        let tls = NWProtocolTLS.Options()
        let options = tls.securityProtocolOptions
        sec_protocol_options_set_local_identity(options, identity)
        sec_protocol_options_set_min_tls_protocol_version(options, .TLSv12)
        // every connection shows its certificates
        sec_protocol_options_set_tls_resumption_enabled(options, false)
        if isServer { sec_protocol_options_set_peer_authentication_required(options, true) }
        sec_protocol_options_set_verify_block(options, { _, _, done in done(true) }, .main)
        return NWParameters(tls: tls)
    }

    static func digestOfPeer(_ connection: NWProtocolTLS.Metadata) -> Data? {
        var digest: Data?
        sec_protocol_metadata_access_peer_certificate_chain(connection.securityProtocolMetadata) { certificate in
            // the first one is of the other side itself
            if digest == nil {
                digest = self.digest(of: sec_certificate_copy_ref(certificate).takeRetainedValue())
            }
        }
        return digest
    }

    private static func digest(of certificate: SecCertificate) -> Data {
        Data(SHA256.hash(data: SecCertificateCopyData(certificate) as Data))
    }

    private static func key(in pem: String) -> SecKey? {
        // macOS wants the RSA key alone, without the 26 bytes before it that tell
        // that it is one
        let data = part("RSA PRIVATE KEY", of: pem) ?? part("PRIVATE KEY", of: pem)?.dropFirst(26)
        guard let data else { return nil }
        let attributes = [kSecAttrKeyType: kSecAttrKeyTypeRSA, kSecAttrKeyClass: kSecAttrKeyClassPrivate]
        return SecKeyCreateWithData(Data(data) as CFData, attributes as CFDictionary, nil)
    }

    private static func part(_ name: String, of pem: String) -> Data? {
        guard let start = pem.range(of: "-----BEGIN \(name)-----"),
              let end = pem.range(of: "-----END \(name)-----", range: start.upperBound..<pem.endIndex) else { return nil }
        return Data(base64Encoded: String(pem[start.upperBound..<end.lowerBound]), options: .ignoreUnknownCharacters)
    }
}
