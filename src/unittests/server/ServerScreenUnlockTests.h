/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "arch/Arch.h"
#include "base/Log.h"

#include <QTest>

//! Unlocking clients with Touch ID or with the server
class ServerScreenUnlockTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void initTestCase();
  void touchId_confirmed_unlocksClientOnce();
  void touchId_denied_asksAgainOnClick();
  void touchId_cursorLeft_lateAnswerUnlocksNothing();
  void touchId_clientLockedAgain_oldAnswerUnlocksNothing();
  void serverUnlocked_unlocksClientWithCursor();

private:
  Arch m_arch;
  Log m_log;
};
