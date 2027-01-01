/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include <string>

//! Proves to another computer that this one knows the same short code
/*!
The code itself is never sent, and what is sent doesn't help to guess it: this
is SPAKE2 (RFC 9382) with P-256, SHA-256, HKDF and HMAC. The certificates of
both computers are part of it, so a computer in between, which has a
certificate of its own, can't pass a proof on.

Each side sends its share(), then its proof(). Use every object for one try.
*/
class CodeProof
{
public:
  enum class Side
  {
    Asking,
    Asked
  };

  //! @p asking and @p asked: the fingerprints of the certificates of both sides
  CodeProof(Side side, const std::string &code, const std::string &asking, const std::string &asked);

  std::string share() const
  {
    return m_share;
  }
  //! Takes the share of the other side; false if it is not a valid one
  bool setOtherShare(const std::string &share);

  //! For the other side; empty before setOtherShare()
  std::string proof() const
  {
    return m_proof;
  }
  //! Whether @p proof shows that the other side knows the code too
  bool accepts(const std::string &proof) const;

private:
  Side m_side;
  std::string m_asking;
  std::string m_asked;
  std::string m_code;   // the code as a number on the curve
  std::string m_secret; // of this side, for this try
  std::string m_share;
  std::string m_proof;
  std::string m_otherProof;
};
