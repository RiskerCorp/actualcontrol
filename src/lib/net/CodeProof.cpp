/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#include "CodeProof.h"

#include <QCryptographicHash>
#include <QMessageAuthenticationCode>
#include <QtEndian>

#include <openssl/bn.h>
#include <openssl/crypto.h>
#include <openssl/ec.h>
#include <openssl/obj_mac.h>

#include <memory>
#include <stdexcept>

// The names in this file are those of RFC 9382: A asks, B is asked.

namespace {

constexpr int kNumberSize = 32;
constexpr int kPointSize = 65; // uncompressed

// RFC 9382, table 1
constexpr auto kM = "02886e2f97ace46e55ba9dd7242579f2993b64e16ef3dcab95afd497333d8fa12f";
constexpr auto kN = "03d8bbd6c639c62937b04d997f38c3770719c629d7014d49a24b4f98baa1292b49";

template <auto free> struct Free
{
  template <typename T> void operator()(T *object) const
  {
    free(object);
  }
};
using Group = std::unique_ptr<EC_GROUP, Free<EC_GROUP_free>>;
using Point = std::unique_ptr<EC_POINT, Free<EC_POINT_free>>;
using Number = std::unique_ptr<BIGNUM, Free<BN_clear_free>>;
using Context = std::unique_ptr<BN_CTX, Free<BN_CTX_free>>;

void check(bool ok)
{
  if (!ok)
    throw std::runtime_error("the proof of the code could not be calculated");
}

//! The curve P-256 and what is calculated on it
struct Curve
{
  Group group{EC_GROUP_new_by_curve_name(NID_X9_62_prime256v1)};
  Context context{BN_CTX_new()};

  Curve()
  {
    check(group && context);
  }

  Number number(const QByteArray &bytes) const
  {
    Number number{BN_bin2bn(reinterpret_cast<const unsigned char *>(bytes.constData()), int(bytes.size()), nullptr)};
    check(number != nullptr);
    return number;
  }

  //! Null if @p bytes is not a point on the curve
  Point point(const QByteArray &bytes) const
  {
    Point point{EC_POINT_new(group.get())};
    check(point != nullptr);
    const auto *data = reinterpret_cast<const unsigned char *>(bytes.constData());
    if (EC_POINT_oct2point(group.get(), point.get(), data, size_t(bytes.size()), context.get()) != 1)
      return nullptr;
    return point;
  }

  //! base * @p a + @p point * @p b, without the first part if @p a is null
  Point multiply(const BIGNUM *a, const EC_POINT *point, const BIGNUM *b) const
  {
    Point result{EC_POINT_new(group.get())};
    check(result && EC_POINT_mul(group.get(), result.get(), a, point, b, context.get()) == 1);
    return result;
  }

  QByteArray bytes(const Point &point) const
  {
    QByteArray bytes(kPointSize, '\0');
    const auto size = EC_POINT_point2oct(
        group.get(), point.get(), POINT_CONVERSION_UNCOMPRESSED, reinterpret_cast<unsigned char *>(bytes.data()),
        size_t(bytes.size()), context.get()
    );
    check(size == kPointSize);
    return bytes;
  }
};

QByteArray numberBytes(const Number &number)
{
  QByteArray bytes(kNumberSize, '\0');
  check(BN_bn2binpad(number.get(), reinterpret_cast<unsigned char *>(bytes.data()), kNumberSize) == kNumberSize);
  return bytes;
}

QByteArray withLength(const QByteArray &part)
{
  QByteArray length(8, '\0');
  qToLittleEndian<quint64>(quint64(part.size()), length.data());
  return length + part;
}

QByteArray hmac(const QByteArray &key, const QByteArray &message)
{
  return QMessageAuthenticationCode::hash(message, key, QCryptographicHash::Sha256);
}

} // namespace

CodeProof::CodeProof(Side side, const QString &code, const QByteArray &asking, const QByteArray &asked)
    : m_side(side),
      m_asking(asking),
      m_asked(asked)
{
  const Curve curve;
  const auto *order = EC_GROUP_get0_order(curve.group.get());

  // The RFC wants a slow hash here, against guessing a password later on. This
  // code is of no use once its try is over.
  const auto w = curve.number(QCryptographicHash::hash(code.toUtf8(), QCryptographicHash::Sha256));
  check(BN_nnmod(w.get(), w.get(), order, curve.context.get()) == 1);
  m_code = numberBytes(w);

  const Number secret{BN_new()};
  check(secret != nullptr);
  do {
    check(BN_priv_rand_range(secret.get(), order) == 1);
  } while (BN_is_zero(secret.get()));
  m_secret = numberBytes(secret);

  const auto mask = curve.point(QByteArray::fromHex(side == Side::Asking ? kM : kN));
  check(mask != nullptr);
  m_share = curve.bytes(curve.multiply(secret.get(), mask.get(), w.get()));
}

bool CodeProof::setOtherShare(const QByteArray &share)
{
  const bool isAsking = m_side == Side::Asking;
  const Curve curve;
  if (share.size() != kPointSize)
    return false;
  const auto other = curve.point(share);
  if (!other)
    return false;

  // K = secret * (share - w * mask)
  const auto mask = curve.point(QByteArray::fromHex(isAsking ? kN : kM));
  check(mask != nullptr);
  const auto unmasked = curve.multiply(nullptr, mask.get(), curve.number(m_code).get());
  check(EC_POINT_invert(curve.group.get(), unmasked.get(), curve.context.get()) == 1);
  check(EC_POINT_add(curve.group.get(), unmasked.get(), other.get(), unmasked.get(), curve.context.get()) == 1);
  if (EC_POINT_is_at_infinity(curve.group.get(), unmasked.get()) == 1)
    return false;
  const auto k = curve.multiply(nullptr, unmasked.get(), curve.number(m_secret).get());

  const auto transcript = withLength(m_asking) + withLength(m_asked) + withLength(isAsking ? m_share : share) +
                          withLength(isAsking ? share : m_share) + withLength(curve.bytes(k)) + withLength(m_code);
  const auto ka = QCryptographicHash::hash(transcript, QCryptographicHash::Sha256).last(16);
  // HKDF without a salt, for one block
  const auto keys = hmac(hmac(QByteArray(32, '\0'), ka), QByteArrayLiteral("ConfirmationKeys\x01"));
  const auto proofA = hmac(keys.first(16), transcript);
  const auto proofB = hmac(keys.last(16), transcript);
  m_proof = isAsking ? proofA : proofB;
  m_otherProof = isAsking ? proofB : proofA;
  return true;
}

bool CodeProof::accepts(const QByteArray &proof) const
{
  return !m_otherProof.isEmpty() && proof.size() == m_otherProof.size() &&
         CRYPTO_memcmp(proof.constData(), m_otherProof.constData(), size_t(proof.size())) == 0;
}
