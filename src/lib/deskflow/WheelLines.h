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
//! than a line counts for the next time: at half speed, two notches are a line
class WheelLines
{
public:
  //! @param delta how far the wheel turned, kNotch for one notch
  //! @param speed 1 scrolls one line for each notch
  int32_t turn(int32_t delta, double speed)
  {
    // turned back: what was left is not to be undone first
    if ((delta < 0 && m_rest > 0) || (delta > 0 && m_rest < 0))
      m_rest = 0;
    m_rest += delta * speed / kNotch;
    const auto lines = static_cast<int32_t>(m_rest);
    m_rest -= lines;
    return lines;
  }

private:
  static constexpr int kNotch = 120;
  double m_rest = 0;
};

} // namespace deskflow
