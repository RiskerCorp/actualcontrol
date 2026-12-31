/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "arch/Arch.h"
#include "base/Log.h"

#include <QTest>

class PacketStreamFilterTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void initTestCase();
  void read_messageInPieces_waitsForWhole();
  void read_messagesTogether_staySeparate();
  void read_tooLongMessage_reportsError();
  void shutdown_messageWaiting_isReadFirst();
  void shutdown_halfMessage_reportsError();

private:
  Arch m_arch;
  Log m_log;
};
