/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "base/LogLevel.h"

TEST(checkLogLevels_Valid)
{
  CHECK_EQUAL(LogLevel::fromOption("Fatal"), LogLevel::Level::Fatal);
  CHECK_EQUAL(LogLevel::fromOption("erRor"), LogLevel::Level::Error);
  CHECK_EQUAL(LogLevel::fromOption("wArning"), LogLevel::Level::Warning);
  CHECK_EQUAL(LogLevel::fromOption("info"), LogLevel::Level::Info);
  CHECK_EQUAL(LogLevel::fromOption("deBug"), LogLevel::Level::Debug);
  CHECK_EQUAL(LogLevel::fromOption("vERBOse"), LogLevel::Level::Verbose);
}

TEST(checkLogLevels_Invalid)
{
  CHECK_EQUAL(LogLevel::fromOption(""), LogLevel::Level::Info);
  CHECK_EQUAL(LogLevel::fromOption("INVALID"), LogLevel::Level::Info);
  CHECK_EQUAL(LogLevel::fromOption("deBug3"), LogLevel::Level::Info);
  CHECK_EQUAL(LogLevel::fromOption("infomatic"), LogLevel::Level::Info);
  CHECK_EQUAL(LogLevel::fromOption("warn"), LogLevel::Level::Info);
}
