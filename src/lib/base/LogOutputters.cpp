/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "base/LogOutputters.h"

#include <filesystem>
#include <fstream>
#include <iostream>

constexpr auto s_logFileSizeLimit = 1024 * 1024; //!< Max Log size before rotating (1Mb)

//
// ConsoleLogOutputter
//

bool ConsoleLogOutputter::write(LogLevel::Level level, const std::string &message)
{
  using enum LogLevel::Level;
  auto &out = level >= Fatal && level <= Warning ? std::cerr : std::cout;
  out << message << std::endl;
  return true;
}

//
// FileLogOutputter
//

FileLogOutputter::FileLogOutputter(const std::string &logFile) : m_fileName(logFile)
{
  // do nothing
}

bool FileLogOutputter::write(LogLevel::Level, const std::string &message)
{
  std::ofstream file(m_fileName, std::ios::app);
  if (!file.is_open())
    return false;

  file << message << std::endl;
  const auto size = file.tellp();
  file.close();

  if (size > s_logFileSizeLimit) {
    std::error_code ignored;
    std::filesystem::rename(m_fileName, m_fileName + ".1", ignored);
  }

  return true;
}
