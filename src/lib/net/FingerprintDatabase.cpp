/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2021 Barrier Contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "FingerprintDatabase.h"

#include <algorithm>
#include <fstream>

void FingerprintDatabase::read(const std::string &path)
{
  std::ifstream file(path);
  std::string line;
  while (std::getline(file, line)) {
    if (line.ends_with('\r'))
      line.pop_back();
    if (const auto fingerprint = Fingerprint::fromDbLine(line); fingerprint.isValid())
      m_fingerprints.push_back(fingerprint);
  }
}

bool FingerprintDatabase::write(const std::string &path) const
{
  std::ofstream file(path);
  for (const auto &fingerprint : m_fingerprints)
    file << fingerprint.toDbLine() << '\n';
  file.close();
  return file.good();
}

void FingerprintDatabase::addTrusted(const Fingerprint &fingerprint)
{
  if (!isTrusted(fingerprint))
    m_fingerprints.push_back(fingerprint);
}

bool FingerprintDatabase::isTrusted(const Fingerprint &fingerprint) const
{
  return std::ranges::find(m_fingerprints, fingerprint) != m_fingerprints.end();
}
