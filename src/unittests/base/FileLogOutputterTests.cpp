/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "base/LogOutputters.h"

namespace {

struct LogFile
{
  const test::TempFolder folder;
  const std::string path = folder / "test.log";
  const std::string rotated = path + ".1";
  FileLogOutputter outputter{path};
};

void growPastSizeLimit(LogFile &log, const std::string &marker)
{
  const std::string padding(64 * 1024, 'x');
  CHECK(log.outputter.write(LogLevel::Level::Info, marker));
  // rotating renames the live log away, so its absence is what ends the loop
  for (int i = 0; i < 64 && std::filesystem::exists(log.path); ++i)
    CHECK(log.outputter.write(LogLevel::Level::Info, padding));
}

} // namespace

TEST(write_multipleMessages_appendsEachLine)
{
  LogFile log;

  CHECK(log.outputter.write(LogLevel::Level::Info, "first"));
  CHECK(log.outputter.write(LogLevel::Level::Info, "second"));

  CHECK_EQUAL(test::readFile(log.path), "first\nsecond\n");
}

TEST(write_sizeLimitExceeded_preservesPreviousLog)
{
  LogFile log;

  growPastSizeLimit(log, "oldest entry");

  CHECK(std::filesystem::exists(log.rotated));
  CHECK(test::readFile(log.rotated).starts_with("oldest entry\n"));

  CHECK(log.outputter.write(LogLevel::Level::Info, "after rotating"));
  CHECK_EQUAL(test::readFile(log.path), "after rotating\n");
}

TEST(write_rotatedLogExists_replacesIt)
{
  LogFile log;

  growPastSizeLimit(log, "first batch");
  CHECK(test::readFile(log.rotated).starts_with("first batch\n"));

  growPastSizeLimit(log, "second batch");
  CHECK(test::readFile(log.rotated).starts_with("second batch\n"));
}
