/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#include "deskflow/WheelLines.h"

#include <QTest>

using deskflow::WheelLines;

class WheelLinesTests : public QObject
{
  Q_OBJECT

private Q_SLOTS:
  void turn_belowOneLine_countsForTheNextNotch()
  {
    WheelLines wheel;
    QCOMPARE(wheel.turn(120, 0.5), 0);
    QCOMPARE(wheel.turn(120, 0.5), 1);
    QCOMPARE(wheel.turn(-120, 1.5), -1);
    QCOMPARE(wheel.turn(-120, 1.5), -2);
  }

  void turn_theOtherWay_scrollsBackAtOnce()
  {
    WheelLines wheel;
    QCOMPARE(wheel.turn(120, 1.75), 1);
    QCOMPARE(wheel.turn(-120, 1), -1);
  }

  void turn_eventOfTheOtherAxis_keepsTheRest()
  {
    WheelLines wheel;
    QCOMPARE(wheel.turn(-120, 0.5), 0);
    QCOMPARE(wheel.turn(0, 0.5), 0);
    QCOMPARE(wheel.turn(-120, 0.5), -1);
  }
};

QTEST_MAIN(WheelLinesTests)
#include "WheelLinesTests.moc"
