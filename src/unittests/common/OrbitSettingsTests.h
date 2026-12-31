/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#include <QTest>

class OrbitSettingsTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void takesOverEverything();
  void leavesExistingSettingsAlone();
  void appStartsWithOrbitSettings();
};
