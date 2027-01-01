/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2003 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include "common/Coordinate.h"
#include "common/Settings.h"
#include "deskflow/MouseTypes.h"

//! Secondary computer interface
/*!
This interface defines the methods common to all platform dependent
secondary computer implementations.
*/
class ISecondaryComputer
{
public:
  ISecondaryComputer()
  {
    loadScrollSettings();
  }

  virtual ~ISecondaryComputer() = default;

  //! Reads the scroll scale settings again
  void loadScrollSettings()
  {
    m_yScrollScale = std::clamp(Settings::value(Settings::Client::YScrollScale).toDouble(), 0.1, 10.0);
    m_xScrollScale = std::clamp(Settings::value(Settings::Client::XScrollScale).toDouble(), 0.1, 10.0);
  }
  //! @name accessors
  //@{

  //! Fake mouse press/release
  /*!
  Synthesize a press or release of mouse button \c id.
  */
  virtual void fakeMouseButton(ButtonID id, bool press) = 0;

  //! Fake mouse move
  /*!
  Synthesize a mouse move to the absolute coordinates \c x,y.
  */
  virtual void fakeMouseMove(int32_t x, int32_t y) = 0;

  //! Fake mouse move
  /*!
  Synthesize a mouse move to the relative coordinates \c dx,dy.
  */
  virtual void fakeMouseRelativeMove(int32_t dx, int32_t dy) const = 0;

  //! Fake mouse wheel
  /*!
  Synthesize a mouse wheel event of \c delta, 120 for each notch, at the
  scroll speed of this computer.
  */
  virtual void fakeMouseWheel(ScrollDelta delta) const = 0;

  //@}

protected:
  double xScrollScale() const
  {
    return m_xScrollScale;
  }
  double yScrollScale() const
  {
    return m_yScrollScale;
  }

private:
  double m_xScrollScale = 1.0;
  double m_yScrollScale = 1.0;
};
