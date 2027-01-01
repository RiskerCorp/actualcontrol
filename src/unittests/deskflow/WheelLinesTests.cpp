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
  CHECK_EQUAL(wheel.turn(120, 0.5), 0);
  CHECK_EQUAL(wheel.turn(120, 0.5), 1);
  CHECK_EQUAL(wheel.turn(-120, 1.5), -1);
  CHECK_EQUAL(wheel.turn(-120, 1.5), -2);
}

TEST(turn_theOtherWay_scrollsBackAtOnce)
{
  WheelLines wheel;
  CHECK_EQUAL(wheel.turn(120, 1.75), 1);
  CHECK_EQUAL(wheel.turn(-120, 1), -1);
}

TEST(turn_eventOfTheOtherAxis_keepsTheRest)
{
  WheelLines wheel;
  CHECK_EQUAL(wheel.turn(-120, 0.5), 0);
  CHECK_EQUAL(wheel.turn(0, 0.5), 0);
  CHECK_EQUAL(wheel.turn(-120, 0.5), -1);
}
