/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include <string>
#include <strings.h>

enum class NetworkProtocol
{
  Unknown = -1,
  Synergy,
  Barrier
};

inline std::string networkProtocolToOption(NetworkProtocol protocol)
{
  switch (protocol) {
  case NetworkProtocol::Synergy:
    return "synergy";
  case NetworkProtocol::Barrier:
    return "barrier";
  default:
    return {};
  }
}

inline std::string networkProtocolToName(NetworkProtocol protocol)
{
  switch (protocol) {
  case NetworkProtocol::Synergy:
    return "Synergy";
  case NetworkProtocol::Barrier:
    return "Barrier";
  default:
    return {};
  }
}

inline NetworkProtocol networkProtocolFromString(const std::string &protocol)
{
  using enum NetworkProtocol;
  for (const auto known : {Synergy, Barrier}) {
    if (strcasecmp(protocol.c_str(), networkProtocolToOption(known).c_str()) == 0)
      return known;
  }
  return Unknown;
}
