/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2012 - 2018 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
 */
#pragma once

#include <stdexcept>

#include <string>

class DisplayInvalidException : public std::runtime_error
{
public:
  explicit DisplayInvalidException(const std::string &msg) : std::runtime_error(msg)
  {
    // do nothing
  }
};
