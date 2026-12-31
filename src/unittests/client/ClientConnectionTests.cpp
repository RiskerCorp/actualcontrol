/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "ClientConnectionTests.h"

#include "ClientFixture.h"

void ClientConnectionTests::initTestCase()
{
  // a password only goes to a client connected over TLS
  Settings::setValue(Settings::Security::TlsEnabled, true);

  m_arch.init();
  static TestAppUtil util;
  new deskflow::core::ipc::CoreIpcServer(this); // not listening
}

void ClientConnectionTests::hello_usableServer_answersWithSharedVersion_data()
{
  QTest::addColumn<QString>("protocol");
  QTest::addColumn<int>("serverMinor");
  QTest::addColumn<int>("answeredMinor");

  QTest::newRow("same version") << "Synergy" << int(kProtocolMinorVersion) << int(kProtocolMinorVersion);
  QTest::newRow("newer server") << "Synergy" << kProtocolMinorVersion + 1 << int(kProtocolMinorVersion);
  QTest::newRow("older server") << "Synergy" << 8 << 8;
  QTest::newRow("oldest server") << "Synergy" << 6 << 6;
  QTest::newRow("Barrier server") << "Barrier" << 8 << 8;
}

void ClientConnectionTests::hello_usableServer_answersWithSharedVersion()
{
  QFETCH(QString, protocol);
  QFETCH(int, serverMinor);
  QFETCH(int, answeredMinor);
  const auto name = protocol.toStdString();

  TestClient client;
  client.connect();
  client.receive(hello(name, 1, serverMinor));

  QCOMPARE(client.connection().m_fromClient, text(hello(name, 1, answeredMinor) + text("client")));
  QVERIFY(client.m_client.isConnected());
  // else it hangs up on a good connection a little later
  QVERIFY(!client.m_client.isConnecting());
}

void ClientConnectionTests::hello_unusableServer_hangsUp_data()
{
  QTest::addColumn<QString>("protocol");
  QTest::addColumn<int>("major");
  QTest::addColumn<int>("minor");

  QTest::newRow("other program") << "Unknown" << 1 << int(kProtocolMinorVersion);
  QTest::newRow("other major version") << "Synergy" << 2 << 8;
  QTest::newRow("too old") << "Synergy" << 1 << 5;
}

void ClientConnectionTests::hello_unusableServer_hangsUp()
{
  QFETCH(QString, protocol);
  QFETCH(int, major);
  QFETCH(int, minor);

  TestClient client;
  client.connect();
  client.connection().m_toClient = text(hello(protocol.toStdString(), major, minor));
  client.m_events.dispatchEvent(Event(EventTypes::StreamInputReady, client.connection().m_socket));

  QVERIFY(!client.isConnectionOpen());
  QCOMPARE(client.connection().m_fromClient, "");
  // the app tries again after this
  QVERIFY(client.m_events.hasAdded(EventTypes::ClientConnectionFailed));
}

void ClientConnectionTests::connect_serverSaysNothing_timesOut()
{
  TestClient client;
  client.connect();
  QVERIFY(client.isConnectionOpen());

  client.m_events.fireTimers();

  QVERIFY(!client.isConnectionOpen());
  QVERIFY(client.m_events.hasAdded(EventTypes::ClientConnectionFailed));
}

void ClientConnectionTests::connection_lost_releasesKeysAndReports()
{
  TestClient client;
  client.connectFully();
  client.enter();
  QCOMPARE(client.platform().m_timesKeysReleased, 0);

  client.loseConnection();

  // else a key held on the server stays down here
  QCOMPARE(client.platform().m_timesKeysReleased, 1);
  QVERIFY(!client.isConnectionOpen());
  QVERIFY(client.m_events.hasAdded(EventTypes::ClientDisconnected));
}

void ClientConnectionTests::receive_brokenMessage_hangsUp()
{
  TestClient client;
  client.connectFully();
  client.enter();

  // a key press with a language of 4 GB
  client.receive(kMsgDKeyDown, bigEndian16('a') + bigEndian16(0) + bigEndian16(1) + bigEndian(0xffffffff));

  QCOMPARE(client.takeSent(kMsgEBad).size(), size_t{1});
  QVERIFY(client.platform().m_typedKeys.empty());
  QVERIFY(!client.isConnectionOpen());
}

void ClientConnectionTests::suspend_whileConnected_reconnectsOnResume()
{
  TestClient client;
  client.connectFully();

  client.dispatch(EventTypes::ComputerSuspend);
  QVERIFY(!client.isConnectionOpen());

  client.dispatch(EventTypes::ComputerResume);
  QVERIFY(client.isConnectionOpen());
  QCOMPARE(client.timesConnected(), size_t{2});
}

void ClientConnectionTests::suspend_connectMeanwhile_waitsForResume()
{
  TestClient client;
  client.dispatch(EventTypes::ComputerSuspend);

  // the timer of the app that connects again goes off
  client.m_client.connect();
  QCOMPARE(client.timesConnected(), size_t{0});

  client.dispatch(EventTypes::ComputerResume);
  QCOMPARE(client.timesConnected(), size_t{1});
}

QTEST_MAIN(ClientConnectionTests)
