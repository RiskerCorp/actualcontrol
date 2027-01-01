/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2021 Barrier Contributors
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "net/Fingerprint.h"
#include "net/FingerprintDatabase.h"

namespace {

const Fingerprint s_first{Fingerprint::Type::Sha1, test::bytes("ABCDEF0001020304050607080910111213141516")};
const Fingerprint s_second{Fingerprint::Type::Sha1, test::bytes("0001020304050607080910111213141516ABCDEF")};

} // namespace

TEST(read_skipsWhatIsNoFingerprint)
{
  const test::TempFolder folder;
  test::writeFile(folder / "trusted", R"(
v2:sha1:01020304ab
v2:sha1:03040506ab
AB:CD:EF:00:01:02:03:04:05:06:07:08:09:10:11:12:13:14:15:16
)");

  FingerprintDatabase db;
  db.read(folder / "trusted");

  CHECK(db.fingerprints() == std::vector{s_first});
}

TEST(write_lineForEach)
{
  const test::TempFolder folder;
  FingerprintDatabase db;
  db.addTrusted(s_first);
  db.addTrusted(s_second);

  CHECK(db.write(folder / "trusted"));

  CHECK_EQUAL(test::readFile(folder / "trusted"), R"(v2:sha1:abcdef0001020304050607080910111213141516
v2:sha1:0001020304050607080910111213141516abcdef
)");
}

TEST(trusted)
{
  Fingerprint trusted1 = {Fingerprint::Type::Sha1, test::bytes("01020304ab")};
  Fingerprint trusted2 = {Fingerprint::Type::Sha1, test::bytes("03040506ab")};
  Fingerprint untrusted = {Fingerprint::Type::Sha1, test::bytes("01020304ac")};

  FingerprintDatabase db;

  db.addTrusted(trusted1);
  CHECK(db.isTrusted(trusted1));
  CHECK(!db.isTrusted(trusted2));
  CHECK(!db.isTrusted(untrusted));

  db.addTrusted(trusted2);
  CHECK(db.isTrusted(trusted1));
  CHECK(db.isTrusted(trusted2));
  CHECK(!db.isTrusted(untrusted));

  CHECK_EQUAL(db.fingerprints().size(), 2u);
}
