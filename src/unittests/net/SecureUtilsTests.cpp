/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2021 Barrier Contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "net/SecureUtils.h"

#include <cstdio>
#include <memory>

#include <openssl/pem.h>

using namespace deskflow;

namespace {

using Certificate = std::unique_ptr<X509, decltype(&X509_free)>;

Certificate read(const std::string &path)
{
  FILE *file = std::fopen(path.c_str(), "r");
  Certificate certificate(file ? PEM_read_X509(file, nullptr, nullptr, nullptr) : nullptr, X509_free);
  if (file)
    std::fclose(file);
  return certificate;
}

} // namespace

TEST(certificateCarriesComputerName)
{
  const test::TempFolder folder;
  const struct Case
  {
    const char *caseName;
    const char *commonName;
    const char *computerName;
  } cases[] = {
      {"name of a computer", "Mac mini de Alex", "Mac mini de Alex"},
      // certificates from before carry a generic name: no computer name
      {"generic", "", ""},
      {"of Orbit", "Orbit", ""},
  };
  for (const auto &[caseName, commonName, computerName] : cases) {
    const test::Case named(caseName);
    const auto path = folder / "certificate.pem";
    generatePemSelfSignedCert(path, 2048, commonName);
    const auto certificate = read(path);
    CHECK(certificate);
    CHECK_EQUAL(sslCertComputerName(certificate.get()), computerName);
    CHECK_EQUAL(sslCertFingerprint(certificate.get(), Fingerprint::Type::Sha256).data.size(), 32u);
  }
  CHECK_EQUAL(sslCertComputerName(nullptr), "");
}
