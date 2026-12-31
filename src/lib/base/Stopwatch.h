/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#pragma once

//! A timer class
/*!
This class measures time intervals.  All time interval measurement
should use this class.
*/
class Stopwatch
{
public:
  /*!
  If triggered == false then the clock starts ticking.  Otherwise it is
  stopped and starts the first time (non-const) getTime() is called.
  */
  explicit Stopwatch(bool triggered = false);
  ~Stopwatch() = default;

  //! @name manipulators
  //@{

  //! Reset the timer to zero
  /*!
  Set the start time to the current time, returning the time since
  the last reset.  This does not remove the trigger if it's set nor
  does it start a stopped clock.  If the clock is stopped then
  subsequent reset()'s will return 0.
  */
  double reset();

  //! Start the timer
  /*!
  Start the stopwatch.  start() removes the trigger, even if the
  stopwatch was already started.
  */
  void start();

  //! Get elapsed time
  /*!
  Returns the time since the last reset() (or calls reset() and
  returns zero if the trigger is set).
  */
  double getTime();
  //@}
  //! @name accessors
  //@{

  // return the time since the last reset().
  //! Get elapsed time
  /*!
  Returns the time since the last reset().  This cannot trigger the
  stopwatch to start and will not clear the trigger.
  */
  double getTime() const;
  //@}

private:
  double getClock() const;

private:
  double m_mark = 0.0;
  bool m_triggered = false;
  bool m_stopped = false;
};
