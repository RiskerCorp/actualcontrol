/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "arch/Arch.h"
#include "base/Log.h"

#include <QTest>

//! The server: clients, input, clipboard and screen saver
class ServerTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void initTestCase();
  void SwitchToComputerInfo_alloc_computer();
  void KeyboardBroadcastInfo_alloc_stateAndComputers();
  void input_goesOnlyToComputerWithCursor();
  void keyboardBroadcast_typesOnChosenComputers();
  void client_disconnectsWithCursor_cursorReturns();
  void client_removedFromConfig_isClosed();
  void client_unknownName_isRefused();
  void client_nameInUse_isRefusedAndFirstStays();
  void clipboard_copiedOnServer_goesAlong_data();
  void clipboard_copiedOnServer_goesAlong();
  void clipboard_copiedOnClient_arrivesOnServer();
  void clipboard_sentAfterNewerCopy_isIgnored();
  void screenSaver_ends_cursorReturnsToClient();
  void screenSaver_clientDisconnectsMeanwhile_staysOnServer();

private:
  Arch m_arch;
  Log m_log;
};
