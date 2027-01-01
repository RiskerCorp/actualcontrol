/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "net/Fingerprint.h"

TEST(test_isValid)
{
  Fingerprint f;

  CHECK(!f.isValid());

  // Always invalid without a type
  f.data = std::string(1, '\x23');
  CHECK(!f.isValid());

  // SHA1 Tests
  f.type = Fingerprint::Type::Sha1;

  // Invalid SHA1, no Data
  f.data.clear();
  CHECK(!f.isValid());

  // Invalid SHA1, 5 bytes
  f.data = std::string(5, '\x23');
  CHECK(!f.isValid());

  // Valid SHA1, 20 bytes
  f.data = std::string(20, '\x23');
  CHECK(f.isValid());

  // Invalid SHA1, 25 bytes
  f.data = std::string(25, '\x23');
  CHECK(!f.isValid());

  // SHA256 Tests
  f.type = Fingerprint::Type::Sha256;

  // Invalid SHA256, no Data
  f.data.clear();
  CHECK(!f.isValid());

  // Invalid SHA256, 16 bytes
  f.data = std::string(16, '\x23');
  CHECK(!f.isValid());

  // Valid SHA256, 32 bytes
  f.data = std::string(32, '\x23');
  CHECK(f.isValid());

  // Invalid SHA256, 50 bytes
  f.data = std::string(50, '\x23');
  CHECK(!f.isValid());
}

TEST(test_toDbLine)
{
  Fingerprint f;

  // Invalid Fingerprints return empty string
  CHECK(f.toDbLine().empty());

  // Always invalid without a type
  f.data = std::string(20, '\x23');
  CHECK(f.toDbLine().empty());

  // Invalid SHA1, type w/o data
  f.type = Fingerprint::Type::Sha1;
  f.data.clear();
  CHECK(f.toDbLine().empty());

  // Valid Sha1
  f.data = std::string(20, '\x23');
  std::string expectedString = "v2:sha1:2323232323232323232323232323232323232323";
  CHECK_EQUAL(f.toDbLine(), expectedString);

  // Valid Sha256
  f.type = Fingerprint::Type::Sha256;
  f.data = std::string(32, '\x23');
  expectedString = "v2:sha256:2323232323232323232323232323232323232323232323232323232323232323";
  CHECK_EQUAL(f.toDbLine(), expectedString);
}

TEST(test_fromDbLine)
{
  Fingerprint expected;

  for (const auto *line : {
           "",
           "abcd",
           "v1:algo:something",
           "v2:algo:01020304ab",
           "v2:sha1:232323232323232323232323232323232323232",
       }) {
    const test::Case named(line);
    CHECK(!Fingerprint::fromDbLine(line).isValid());
  }

  // Test V1 Only support Sha1
  expected.type = Fingerprint::Type::Sha1;
  expected.data = std::string(20, '\x23');
  auto actual = Fingerprint::fromDbLine("23:23:23:23:23:23:23:23:23:23:23:23:23:23:23:23:23:23:23:23");
  CHECK_EQUAL(actual, expected);

  // V1 does not support SHA256
  expected.type = Fingerprint::Type::Sha256;
  expected.data = std::string(32, '\x23');
  actual = Fingerprint::fromDbLine(
      "23:23:23:23:23:23:23:23:23:23:23:23:23:23:23:23:23:23:23:23:23:23:23:23:23:23:23:23:23:23:23:23"
  );
  CHECK_DIFFERENT(actual, expected);

  // V2 SHA1 Test
  expected.type = Fingerprint::Type::Sha1;
  expected.data = std::string(20, '\x23');
  actual = Fingerprint::fromDbLine("v2:sha1:2323232323232323232323232323232323232323");
  CHECK_EQUAL(actual, expected);

  // V2 SHA1 Invalid Input
  actual = Fingerprint::fromDbLine("v2:sha1:23232323232323232323232323232323232323");
  CHECK_DIFFERENT(actual, expected);

  // V2 SHA256 Test
  expected.type = Fingerprint::Type::Sha256;
  expected.data = std::string(32, '\x23');
  actual = Fingerprint::fromDbLine("v2:sha256:2323232323232323232323232323232323232323232323232323232323232323");
  CHECK_EQUAL(actual, expected);

  // V2 SHA256 Invalid Input
  actual = Fingerprint::fromDbLine("v2:sha256:232323232323232323232323232323232323232323232323232323");
  CHECK_DIFFERENT(actual, expected);
}

TEST(toHex_twoDigitsForEachByte)
{
  const auto data = test::bytes("28FD0A988A0E");
  CHECK_EQUAL(toHex(data), "28FD0A988A0E");
  CHECK_EQUAL(toHex(data, true), "28:FD:0A:98:8A:0E");
  CHECK_EQUAL(toHex("", true), "");
}
