/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include <string>

//! What the core is started with
struct CoreArguments
{
  enum class Mode
  {
    None,
    Server,
    Client
  };

  //! Exits the program if it only has to show something, or makes no sense
  static CoreArguments parse(int argc, char **argv);

  Mode mode = Mode::None;
  std::string settingsFile; //!< Empty for the one of the user
  bool newInstance = false; //!< Also if another core runs
};
