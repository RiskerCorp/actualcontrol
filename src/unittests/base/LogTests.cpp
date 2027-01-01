/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2024 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "base/Log.h"
#include <clocale>
#include <iostream>
#include <sstream>

namespace {

Log s_log;

} // namespace

#define LEVEL_PRINT "%z\057"
#define LEVEL_ERR "%z\061"
#define LEVEL_INFO "%z\063"

//! The words in @p in, without the time
std::string sanitizeBuffer(std::stringstream &in)
{
  std::string text;
  for (std::string word; in >> word;) {
    if (!word.starts_with('['))
      text += (text.empty() ? "" : " ") + word;
  }
  return text;
}

SETUP()
{
  std::setlocale(LC_NUMERIC, "C");
  s_log.setFilter(LogLevel::Level::Debug);
}

TEST(printWithErrorValidOutput)
{
  std::stringstream buffer;
  std::streambuf *old = std::cerr.rdbuf(buffer.rdbuf());

  s_log.print(nullptr, 0, LEVEL_ERR "test message");

  auto string = sanitizeBuffer(buffer);
  std::cerr.rdbuf(old);

  CHECK_EQUAL(string, "ERROR: test message");
}

TEST(printTestPrintLevel)
{
  std::stringstream buffer;
  std::streambuf *old = std::cout.rdbuf(buffer.rdbuf());

  s_log.print(nullptr, 0, LEVEL_PRINT "test message");

  auto string = sanitizeBuffer(buffer);
  std::cout.rdbuf(old);

  CHECK_EQUAL(string, "test message");
}

TEST(printTestWithArgs)
{
  std::stringstream buffer;
  std::streambuf *old = std::cout.rdbuf(buffer.rdbuf());

  s_log.print(nullptr, 0, LEVEL_INFO "test %s", "IamARG");

  auto string = sanitizeBuffer(buffer);
  std::cout.rdbuf(old);

  CHECK_EQUAL(string, "INFO: test IamARG");
}

TEST(printTestLogString)
{
  std::stringstream buffer;
  std::streambuf *old = std::cout.rdbuf(buffer.rdbuf());

  const std::string longString(10000, 'a');
  s_log.print(nullptr, 0, LEVEL_INFO "%s", longString.c_str());

  auto string = sanitizeBuffer(buffer);
  std::cout.rdbuf(old);

  CHECK_EQUAL(string, "INFO: " + longString);
}

TEST(printLevelToHigh)
{
  std::stringstream buffer;
  std::streambuf *old = std::cout.rdbuf(buffer.rdbuf());

  s_log.print(CLOG_VERBOSE "test message");

  auto string = sanitizeBuffer(buffer);
  std::cout.rdbuf(old);

  CHECK_EQUAL(string, "");
}

TEST(printInfoWithFileAndLine)
{
  std::stringstream buffer;
  std::streambuf *old = std::cout.rdbuf(buffer.rdbuf());

  s_log.print("test file", 123, LEVEL_INFO "test message");

  auto string = sanitizeBuffer(buffer);
  std::cout.rdbuf(old);

  CHECK_EQUAL(string, "INFO: test message test file:123");
}

TEST(printErrWithFileAndLine)
{
  std::stringstream buffer;
  std::streambuf *old = std::cerr.rdbuf(buffer.rdbuf());

  s_log.print("test file", 123, LEVEL_ERR "test message");

  auto string = sanitizeBuffer(buffer);
  std::cerr.rdbuf(old);

  CHECK_EQUAL(string, "ERROR: test message test file:123");
}
