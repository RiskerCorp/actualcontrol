/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2027 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include <cstdlib>
#include <string>

//! The home folder of the user
inline std::string homePath()
{
  const auto *home = std::getenv("HOME");
  return home != nullptr && *home != '\0' ? home : "/";
}
