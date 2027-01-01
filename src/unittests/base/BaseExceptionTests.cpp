/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2014 - 2021 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "base/BaseException.h"

TEST(empty)
{
  BaseException BaseException;
  const char *result = BaseException.what();

  CHECK_EQUAL(result, "");
}

TEST(nonEmpty)
{
  BaseException BaseException("test");
  const char *result = BaseException.what();

  CHECK_EQUAL(result, "test");
}
