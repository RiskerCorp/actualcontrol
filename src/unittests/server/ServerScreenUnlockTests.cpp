/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2014 - 2016 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "ServerScreenUnlockTests.h"

#include "ServerFixture.h"

void ServerScreenUnlockTests::initTestCase()
{

  m_arch.init();
  static TestAppUtil util;
  new deskflow::core::ipc::CoreIpcServer(this); // not listening
}

void ServerScreenUnlockTests::touchId_confirmed_unlocksClientOnce()
{
  TestServer server;
  auto &client = server.connect();
  client.m_unlockToken = "token";

  server.moveTo(999, 400);
  QCOMPARE(server.platform().m_touchIdPrompts, 1u);
  server.answerTouchId(1, true);
  QCOMPARE(client.takeLog(), "enter 0,500, unlock token");

  // it takes a moment to unlock: the mouse must not ask again
  server.moveBy(1, 1);
  server.click();
  QCOMPARE(server.platform().m_touchIdPrompts, 1u);
}

void ServerScreenUnlockTests::touchId_denied_asksAgainOnClick()
{
  TestServer server;
  auto &client = server.connect();
  client.m_unlockToken = "token";
  server.moveTo(999, 400);

  server.answerTouchId(1, false);
  server.moveBy(1, 0);
  QCOMPARE(client.takeLog(), "enter 0,500, move 1,500");
  QCOMPARE(server.platform().m_touchIdPrompts, 1u);

  server.click();
  QCOMPARE(server.platform().m_touchIdPrompts, 2u);
}

void ServerScreenUnlockTests::touchId_cursorLeft_lateAnswerUnlocksNothing()
{
  TestServer server;
  auto &client = server.connect();
  client.m_unlockToken = "token";
  server.moveTo(999, 400);
  QVERIFY(server.platform().m_touchIdShows);

  server.moveBy(-1, 0);
  QVERIFY(!server.platform().m_touchIdShows);
  server.answerTouchId(1, true);

  QCOMPARE(client.takeLog(), "enter 0,500, leave");
}

void ServerScreenUnlockTests::touchId_clientLockedAgain_oldAnswerUnlocksNothing()
{
  TestServer server;
  auto &client = server.connect();
  client.m_unlockToken = "first";
  server.moveTo(999, 400);

  server.unlockTokenChanged(client, "second");
  QVERIFY(!server.platform().m_touchIdShows);
  server.answerTouchId(1, true);

  QCOMPARE(client.takeLog(), "enter 0,500");
}

void ServerScreenUnlockTests::serverUnlocked_unlocksClientWithCursor()
{
  TestServer server;
  auto &client = server.connect();
  server.platform().m_locked = true;
  server.letTimePass();
  client.m_unlockToken = "token";

  // no prompt behind the lock screen
  server.moveTo(999, 400);
  QCOMPARE(server.platform().m_touchIdPrompts, 0u);

  server.platform().m_locked = false;
  server.letTimePass();
  QCOMPARE(client.takeLog(), "enter 0,500, unlock token");
}

QTEST_MAIN(ServerScreenUnlockTests)
