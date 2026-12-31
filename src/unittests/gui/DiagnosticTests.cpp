/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#include "DiagnosticTests.h"

#include "common/OrbitSettings.h"
#include "common/Settings.h"
#include "gui/Diagnostic.h"

void DiagnosticTests::clearedSettingsStayCleared()
{
  // see TestSettings.cpp: a folder of this test's own
  const auto orbit = qEnvironmentVariable("XDG_CONFIG_HOME") + "/Orbit";
  QVERIFY(QDir().mkpath(orbit));
  QSettings(orbit + "/Orbit.conf", QSettings::IniFormat).setValue(Settings::Client::RemoteHost, "mini.local");
  QCOMPARE(Settings::value(Settings::Client::RemoteHost).toString(), "mini.local");

  const auto folder = Settings::settingsPath();
  deskflow::gui::diagnostic::clearSettings(false);

  // what the app does when it starts again: Orbit's settings must not return
  QVERIFY(!importOrbitSettings(orbit, folder));
  QVERIFY(QDir(folder).isEmpty());
}

QTEST_MAIN(DiagnosticTests)
