/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "arch/Arch.h"
#include "base/Log.h"

#include <QTest>

//! Unlocking this Mac for the server
class ClientScreenUnlockTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void initTestCase();
  void unlockScreen_notPossible_isNotOffered_data();
  void unlockScreen_notPossible_isNotOffered();
  void unlockScreen_staysLocked_typesPassword();
  void unlockScreen_wrongOrUsedToken_isIgnored();
  void unlockScreen_unlockedBeforeTyping_typesNothing();
  void unlockScreen_unlockedWhileTyping_stopsTyping();
  void unlockScreen_connectionLostWhileTyping_stopsTyping();

private:
  Arch m_arch;
  Log m_log;
};
