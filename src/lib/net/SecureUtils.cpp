/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2021 Barrier Contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "SecureUtils.h"

#include "base/FinalAction.h"
#include "base/String.h"
#include "common/Constants.h"

#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/x509.h>
#include <openssl/x509v3.h>

#include <array>
#include <cstdio>
#include <stdexcept>

namespace deskflow {

namespace {

const EVP_MD *digestForType(Fingerprint::Type type)
{
  switch (type) {
  case Fingerprint::Type::Sha1:
    return EVP_sha1();
  case Fingerprint::Type::Sha256:
    return EVP_sha256();
  default:
    break;
  }
  throw std::runtime_error("Unknown fingerprint type " + std::to_string(static_cast<int>(type)));
}

//! At most @p count characters of UTF-8 @p text
std::string firstCharacters(const std::string &text, size_t count)
{
  size_t end = 0;
  for (; end < text.size(); ++end) {
    const bool isStart = (text[end] & 0xc0) != 0x80;
    if (isStart && count-- == 0)
      break;
  }
  return text.substr(0, end);
}

} // namespace

Fingerprint sslCertFingerprint(const X509 *cert, Fingerprint::Type type)
{
  if (!cert) {
    throw std::runtime_error("certificate is null");
  }

  unsigned char digest[EVP_MAX_MD_SIZE];
  unsigned int digestLength = 0;

  if (int result = X509_digest(cert, digestForType(type), digest, &digestLength); result <= 0) {
    throw std::runtime_error("failed to calculate fingerprint, digest result: " + std::to_string(result));
  }

  return {type, std::string(reinterpret_cast<const char *>(digest), digestLength)};
}

std::string sslCertComputerName(const X509 *cert)
{
  if (cert == nullptr)
    return {};
  const auto *subject = X509_get_subject_name(cert);
  const int index = X509_NAME_get_index_by_NID(subject, NID_commonName, -1);
  if (index < 0)
    return {};
  const auto *data = X509_NAME_ENTRY_get_data(X509_NAME_get_entry(subject, index));
  unsigned char *utf8 = nullptr;
  const int length = ASN1_STRING_to_UTF8(&utf8, data);
  if (length < 0)
    return {};
  const auto name = string::trimmed(std::string(reinterpret_cast<const char *>(utf8), length));
  OPENSSL_free(utf8);
  // the name of the app, not of a computer; Orbit and Deskflow certificates stay in use
  for (const auto *appName : std::array{kAppName, "Orbit", "Deskflow"}) {
    if (name == appName)
      return {};
  }
  return name;
}

void generatePemSelfSignedCert(const std::string &path, int keyLength, const std::string &commonName)
{
  auto expirationDays = 365;

  auto *privateKey = EVP_RSA_gen(keyLength);
  if (!privateKey) {
    throw std::runtime_error("failed to generate a " + std::to_string(keyLength) + "bit key for certificate");
  }
  auto privateKeyFree = finally([privateKey]() { EVP_PKEY_free(privateKey); });

  auto *cert = X509_new();
  if (!cert) {
    throw std::runtime_error("could not allocate certificate");
  }
  auto certFree = finally([cert]() { X509_free(cert); });

  ASN1_INTEGER_set(X509_get_serialNumber(cert), 1);
  X509_gmtime_adj(X509_get_notBefore(cert), 0);
  X509_gmtime_adj(X509_get_notAfter(cert), expirationDays * 24 * 3600);
  X509_set_pubkey(cert, privateKey);

  auto *name = X509_NAME_new();
  if (!name) {
    throw std::runtime_error("could not allocate subject name");
  }
  // a common name is at most 64 characters
  const auto cn = firstCharacters(commonName.empty() ? kAppName : commonName, 64);
  X509_NAME_add_entry_by_txt(name, "CN", MBSTRING_UTF8, reinterpret_cast<const unsigned char *>(cn.c_str()), -1, -1, 0);
  X509_set_subject_name(cert, name);
  X509_set_issuer_name(cert, name);
  X509_NAME_free(name);

  X509_sign(cert, privateKey, EVP_sha256());

  auto fp = std::fopen(path.c_str(), "w");

  if (!fp) {
    throw std::runtime_error("could not open certificate output path");
  }
  auto fileClose = finally([fp]() { std::fclose(fp); });

  PEM_write_PrivateKey(fp, privateKey, nullptr, nullptr, 0, nullptr, nullptr);
  PEM_write_X509(fp, cert);
}

} // namespace deskflow
