/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2021 Barrier Contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include "Fingerprint.h"

#include <string>
#include <vector>

//! The computers the user trusts, in a file with a line for each
class FingerprintDatabase
{
public:
  void read(const std::string &path);
  bool write(const std::string &path) const;

  void addTrusted(const Fingerprint &fingerprint);
  bool isTrusted(const Fingerprint &fingerprint) const;

  const std::vector<Fingerprint> &fingerprints() const
  {
    return m_fingerprints;
  }

private:
  std::vector<Fingerprint> m_fingerprints;
};
