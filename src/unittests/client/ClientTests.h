/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "arch/Arch.h"
#include "base/Log.h"

#include <QTest>

//! The client: mouse and clipboard
class ClientTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void initTestCase();
  void mouse_manyMovesAtOnce_endsAtLast();
  void mouse_afterResolutionChange_waitsForServer();
  void clipboard_copiedHere_isSentOnceOnLeaving();
  void clipboard_copiedHereWhileAway_isSentAtOnce();
  void clipboard_fromServer_isNotSentBack();
  void clipboard_overLimitOfServer_isNotSent();

private:
  Arch m_arch;
  Log m_log;
};
