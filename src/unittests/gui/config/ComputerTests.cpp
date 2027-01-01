/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2024 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#include "ComputerTests.h"

#include "common/Settings.h"
#include "gui/config/Computer.h"

void ComputerTests::initTestCase()
{
  QDir dir;
  QVERIFY(dir.mkpath(m_settingsPath));

  QFile oldSettings(m_settingsFile);
  if (oldSettings.exists())
    oldSettings.remove();

  Settings::setSettingsFile(m_settingsFile);
}

void ComputerTests::basicFunctionality()
{
  Computer computer;
  QVERIFY(computer.isNull());

  computer.setName("stub");
  QVERIFY(!computer.isNull());

  computer.saveSettings(Settings::proxy());
  computer.loadSettings(Settings::proxy());
  QCOMPARE("stub", computer.name());
}

void ComputerTests::setDeadCorner_withoutSize_getsOneAndIsSaved()
{
  using enum ComputerConfig::SwitchCorner;
  using Keys = Settings::Computer;
  // on, but without a size: it does nothing
  Settings::setValue(Keys::SwitchCornerTopLeft.arg("mac"), true);
  Settings::setValue(Keys::SwitchCornerSize.arg("mac"), 0);
  Settings::proxy().setValue("name", "mac");
  Computer computer;
  computer.loadSettings(Settings::proxy());
  QVERIFY(!computer.isDeadCorner(TopLeft));

  computer.setDeadCorner(BottomRight, true);
  computer.saveSettings(Settings::proxy());

  QVERIFY(Settings::value(Keys::SwitchCornerSize.arg("mac")).toInt() > 0);
  QVERIFY(Settings::value(Keys::SwitchCornerBottomRight.arg("mac")).toBool());
  // it must not start to work along with the other
  QVERIFY(!Settings::value(Keys::SwitchCornerTopLeft.arg("mac")).toBool());

  // a size set in the settings file stays
  Settings::setValue(Keys::SwitchCornerSize.arg("mac"), 80);
  computer.loadSettings(Settings::proxy());
  computer.setDeadCorner(TopRight, true);
  computer.saveSettings(Settings::proxy());
  QCOMPARE(Settings::value(Keys::SwitchCornerSize.arg("mac")).toInt(), 80);
}

QTEST_MAIN(ComputerTests)
