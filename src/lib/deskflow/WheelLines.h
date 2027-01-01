/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include <cstdint>

namespace deskflow {

//! Turns the turning of a mouse wheel into whole lines to scroll. What is less
//! than a line counts for the next time: two half notches are a line
class WheelLines
{
public:
  //! @param delta how far the wheel turned, kNotch for one notch
  int32_t turn(int32_t delta)
  {
    // turned back: what was left is not to be undone first
    if ((delta < 0 && m_rest > 0) || (delta > 0 && m_rest < 0))
      m_rest = 0;
    m_rest += delta;
    const int32_t lines = m_rest / kNotch;
    m_rest %= kNotch;
    return lines;
  }

private:
  static constexpr int32_t kNotch = 120;
  int32_t m_rest = 0;
};

} // namespace deskflow
