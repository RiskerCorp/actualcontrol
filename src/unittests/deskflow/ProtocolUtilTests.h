/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "arch/Arch.h"
#include "base/Log.h"

#include <QTest>

class ProtocolUtilTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void initTestCase();
  void readf_stringAtLimit_isRead();
  void readf_stringBeyondLimit_isRefused();
  void readf_stringBeyondLimit_isRefused_data();

private:
  Arch m_arch;
  Log m_log;
};
