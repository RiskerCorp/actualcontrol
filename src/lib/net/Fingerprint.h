/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include <string>

//! What a certificate is known by
struct Fingerprint
{
  enum class Type
  {
    Invalid,
    Sha1,
    Sha256
  };

  Type type = Type::Invalid;
  std::string data; //!< The bytes

  bool isValid() const;
  bool operator==(const Fingerprint &other) const = default;

  //! A line of a file with trusted computers; empty if this is not valid
  std::string toDbLine() const;
  static Fingerprint fromDbLine(const std::string &line);
};

//! @p bytes as hexadecimal digits, with a colon between them if @p separated
std::string toHex(const std::string &bytes, bool separated = false);
//! What is no digit in @p text is skipped
std::string fromHex(const std::string &text);
