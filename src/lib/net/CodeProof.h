/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include <QByteArray>
#include <QString>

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
  CodeProof(Side side, const QString &code, const QByteArray &asking, const QByteArray &asked);

  QByteArray share() const
  {
    return m_share;
  }
  //! Takes the share of the other side; false if it is not a valid one
  bool setOtherShare(const QByteArray &share);

  //! For the other side; empty before setOtherShare()
  QByteArray proof() const
  {
    return m_proof;
  }
  //! Whether @p proof shows that the other side knows the code too
  bool accepts(const QByteArray &proof) const;

private:
  Side m_side;
  QByteArray m_asking;
  QByteArray m_asked;
  QByteArray m_code;   // the code as a number on the curve
  QByteArray m_secret; // of this side, for this try
  QByteArray m_share;
  QByteArray m_proof;
  QByteArray m_otherProof;
};
