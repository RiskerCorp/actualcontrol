/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "deskflow/WheelLines.h"

using deskflow::WheelLines;

TEST(turn_belowOneLine_countsForTheNextNotch)
{
  WheelLines wheel;
  CHECK_EQUAL(wheel.turn(60), 0);
  CHECK_EQUAL(wheel.turn(60), 1);
  CHECK_EQUAL(wheel.turn(-180), -1);
  CHECK_EQUAL(wheel.turn(-180), -2);
}

TEST(turn_theOtherWay_scrollsBackAtOnce)
{
  WheelLines wheel;
  CHECK_EQUAL(wheel.turn(210), 1);
  CHECK_EQUAL(wheel.turn(-120), -1);
}

TEST(turn_eventOfTheOtherAxis_keepsTheRest)
{
  WheelLines wheel;
  CHECK_EQUAL(wheel.turn(-60), 0);
  CHECK_EQUAL(wheel.turn(0), 0);
  CHECK_EQUAL(wheel.turn(-60), -1);
}
