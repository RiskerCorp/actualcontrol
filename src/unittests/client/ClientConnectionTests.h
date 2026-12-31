/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "arch/Arch.h"
#include "base/Log.h"

#include <QTest>

//! Connecting to a server, and losing it
class ClientConnectionTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void initTestCase();
  void hello_usableServer_answersWithSharedVersion_data();
  void hello_usableServer_answersWithSharedVersion();
  void hello_unusableServer_hangsUp_data();
  void hello_unusableServer_hangsUp();
  void connect_serverSaysNothing_timesOut();
  void connection_lost_releasesKeysAndReports();
  void receive_brokenMessage_hangsUp();
  void suspend_whileConnected_reconnectsOnResume();
  void suspend_connectMeanwhile_waitsForResume();

private:
  Arch m_arch;
  Log m_log;
};
