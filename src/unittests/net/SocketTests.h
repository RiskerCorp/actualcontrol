/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "arch/Arch.h"
#include "base/Log.h"

#include <QTest>

class SocketTests : public QObject
{
  Q_OBJECT
private Q_SLOTS:
  void initTestCase();
  void data_bothWays_arrivesWhole_data();
  void data_bothWays_arrivesWhole();
  void data_overBufferWhileBusy_arrivesWhole_data();
  void data_overBufferWhileBusy_arrivesWhole();
  void close_afterSending_otherSideGetsEverything_data();
  void close_afterSending_otherSideGetsEverything();
  void listen_secondClient_connectsToo_data();
  void listen_secondClient_connectsToo();
  void listen_afterCallerHungUp_acceptsTheNext_data();
  void listen_afterCallerHungUp_acceptsTheNext();
  void flush_otherSideTakesNothing_givesUp();
  void connect_nobodyListens_fails_data();
  void connect_nobodyListens_fails();
  void tls_serverNotTrusted_clientHangsUp_data();
  void tls_serverNotTrusted_clientHangsUp();
  void tls_clientNotTrusted_serverRefuses_data();
  void tls_clientNotTrusted_serverRefuses();
  void tls_clientWithoutTls_isRefusedAndNextOneConnects();

private:
  Arch m_arch;
  Log m_log;
};
