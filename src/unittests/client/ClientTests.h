/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "arch/Arch.h"
#include "base/Log.h"

#include <QTemporaryDir>
#include <QTest>

class ClientTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void initTestCase();
  void unlockScreen_staysLocked_typesPassword();
  void unlockScreen_unlockedBeforeTyping_typesNothing();
  void unlockScreen_unlockedWhileTyping_stopsTyping();

private:
  Arch m_arch;
  Log m_log;
  QTemporaryDir m_settingsDir;
};
