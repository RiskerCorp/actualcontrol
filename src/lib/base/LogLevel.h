/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include <array>
#include <string>
#include <string_view>
#include <strings.h>

namespace LogLevel {

//! The logging priority levels in order of highest to lowest priority.
enum class Level
{
  Print = -1, //!< For print only (no file or time)
  Fatal,      //!< For fatal errors
  Error,      //!< For serious errors
  Warning,    //!< For minor errors and warnings
  Info,       //!< For informational messages
  Debug,      //!< For important debugging messages
  Verbose     //!< For verbose debugging messages
};

//! Valid values for the log level option
inline constexpr std::array kOptions{"FATAL", "ERROR", "WARNING", "INFO", "DEBUG", "VERBOSE"};

inline std::string toOption(Level level)
{
  const auto index = static_cast<int>(level);
  return index < 0 || index >= static_cast<int>(kOptions.size()) ? "" : kOptions[index];
}

inline bool isOption(const std::string &option)
{
  for (const auto *known : kOptions) {
    if (strcasecmp(option.c_str(), known) == 0)
      return true;
  }
  return false;
}

//! Info if @p option is none of them
inline Level fromOption(const std::string &option)
{
  for (size_t i = 0; i < kOptions.size(); ++i) {
    if (strcasecmp(option.c_str(), kOptions[i]) == 0)
      return static_cast<Level>(i);
  }
  return Level::Info;
}

} // namespace LogLevel
