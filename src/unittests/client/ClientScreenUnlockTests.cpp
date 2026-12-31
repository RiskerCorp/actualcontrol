/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "ClientScreenUnlockTests.h"

#include "ClientFixture.h"

void ClientScreenUnlockTests::initTestCase()
{
  // a password only goes to a client connected over TLS
  Settings::setValue(Settings::Security::TlsEnabled, true);

  m_arch.init();
  static TestAppUtil util;
  new deskflow::core::ipc::CoreIpcServer(this); // not listening
}

void ClientScreenUnlockTests::unlockScreen_notPossible_isNotOffered_data()
{
  QTest::addColumn<bool>("tls");
  QTest::addColumn<QString>("password");
  QTest::addColumn<int>("serverMinor");
  QTest::addColumn<int>("messages");

  QTest::newRow("no TLS") << false << "secret" << int(kProtocolMinorVersion) << 1;
  QTest::newRow("no password stored") << true << "" << int(kProtocolMinorVersion) << 1;
  QTest::newRow("server that does not know it") << true << "secret" << 12 << 0;
}

void ClientScreenUnlockTests::unlockScreen_notPossible_isNotOffered()
{
  QFETCH(bool, tls);
  QFETCH(QString, password);
  QFETCH(int, serverMinor);
  QFETCH(int, messages);

  Settings::setValue(Settings::Security::TlsEnabled, tls);
  const auto cleanup = qScopeGuard([] { Settings::setValue(Settings::Security::TlsEnabled, true); });
  TestClient client;
  client.platform().m_locked = true;
  client.platform().m_unlockPassword = password.toStdString();
  client.connectFully(serverMinor);

  // locked, and no token to unlock it with
  const std::vector<std::string> expected(messages, '\1' + text(""));
  QCOMPARE(client.takeSent(kMsgDScreenLockState), expected);
}

void ClientScreenUnlockTests::unlockScreen_staysLocked_typesPassword()
{
  LockedClient client;
  client.unlock(client.m_token);

  client.type(passwordKeys().size());

  QCOMPARE(client.platform().m_typedKeys, passwordKeys());
  QCOMPARE(client.platform().m_clicks, 1);
}

void ClientScreenUnlockTests::unlockScreen_wrongOrUsedToken_isIgnored()
{
  LockedClient client;
  QCOMPARE(client.m_token.size(), size_t{32});

  client.unlock("");
  client.unlock(std::string(32, '0'));
  QCOMPARE(client.platform().m_timesWoken, 0);

  client.unlock(client.m_token);
  client.unlock(client.m_token);
  QCOMPARE(client.platform().m_timesWoken, 1);
}

void ClientScreenUnlockTests::unlockScreen_unlockedBeforeTyping_typesNothing()
{
  LockedClient client;
  client.unlock(client.m_token);
  QCOMPARE(client.platform().m_timesWoken, 1);

  // Touch ID or a watch on the client itself, while its display wakes
  client.platform().m_locked = false;
  client.type(1);

  // it would go to whatever app is in front
  QVERIFY(client.platform().m_typedKeys.empty());
  QCOMPARE(client.platform().m_clicks, 0);
}

void ClientScreenUnlockTests::unlockScreen_unlockedWhileTyping_stopsTyping()
{
  LockedClient client;
  client.unlock(client.m_token);

  client.type(2);
  client.platform().m_locked = false;
  client.type(passwordKeys().size());

  QCOMPARE(client.platform().m_typedKeys.size(), size_t{2});
}

void ClientScreenUnlockTests::unlockScreen_connectionLostWhileTyping_stopsTyping()
{
  LockedClient client;
  client.unlock(client.m_token);

  client.type(2);
  client.loseConnection();
  client.m_events.fireTimers();

  QCOMPARE(client.platform().m_typedKeys.size(), size_t{2});
}

QTEST_MAIN(ClientScreenUnlockTests)
