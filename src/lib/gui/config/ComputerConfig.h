/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2012 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include <cstdint>

/// @brief Computer configuration base class
class ComputerConfig
{

public:
  enum class SwitchCorner : int8_t
  {
    TopLeft,
    TopRight,
    BottomLeft,
    BottomRight
  };
  enum class Fix : int8_t
  {
    CapsLock,
    NumLock,
    ScrollLock
  };

protected:
  explicit ComputerConfig() = default;
  ~ComputerConfig() = default;
};
