/*
 * Actual Control -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include <ApplicationServices/ApplicationServices.h>
#include <cmath>
#include <cstdint>

namespace deskflow::osx {

//! Primary: keeps the cursor in place while the mouse controls a client.
//! macOS only lets the frontmost app disconnect the mouse from the cursor, and
//! swallowing the moves does not stop the cursor either. So it is put back
//! after every move. Event tap thread only.
class CursorHold
{
public:
  //! Marks the event that follows each time the cursor is put back. It passes
  //! our event tap in order with the real moves, which tells them apart: the
  //! ones before it still started from the old place.
  static constexpr int64_t kMarkerTag = 0x41434348; // 'ACCH'

  struct Motion
  {
    int32_t m_dx;
    int32_t m_dy;
  };

  //! Where to put the cursor back. Never the same place twice in a row: macOS
  //! does not notice the swallowed moves and ignores a jump to where it thinks
  //! the cursor already is.
  CGPoint nextPlace(CGPoint home)
  {
    m_beside = !m_beside;
    return CGPointMake(home.x + (m_beside ? 1 : 0), home.y);
  }

  //! The cursor is here without the mouse having moved for the client.
  void placedAt(CGPoint at)
  {
    m_at = at;
  }

  //! Whole pixels the mouse moved. The delta in the event is of no use: macOS
  //! counts our own jumps in it.
  Motion movedTo(CGPoint at)
  {
    m_restX += at.x - m_at.x;
    m_restY += at.y - m_at.y;
    m_at = at;
    const Motion motion{static_cast<int32_t>(std::trunc(m_restX)), static_cast<int32_t>(std::trunc(m_restY))};
    m_restX -= motion.m_dx;
    m_restY -= motion.m_dy;
    return motion;
  }

private:
  CGPoint m_at = {0, 0};
  double m_restX = 0; // slow moves are fractions of a pixel
  double m_restY = 0;
  bool m_beside = false;
};

} // namespace deskflow::osx
