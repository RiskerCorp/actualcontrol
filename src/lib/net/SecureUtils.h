/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2021 Barrier Contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include "Fingerprint.h"

#include <openssl/x509.h>

#include <string>

namespace deskflow {

Fingerprint sslCertFingerprint(const X509 *cert, Fingerprint::Type type);

//! @param commonName the computer's name: peers show it when asked to trust
//! this certificate
void generatePemSelfSignedCert(const std::string &path, int keyLength = 2048, const std::string &commonName = {});

//! The common name of a certificate's subject, or nothing for the generic
//! name of certificates made before it carried the computer's name
std::string sslCertComputerName(const X509 *cert);

} // namespace deskflow
