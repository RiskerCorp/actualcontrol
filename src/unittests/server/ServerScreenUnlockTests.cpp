/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2014 - 2016 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "arch/Arch.h"
#include "base/Log.h"

#include "ServerFixture.h"

// Unlocking clients with Touch ID or with the server

namespace {

Arch s_arch;
Log s_log;

} // namespace

SETUP()
{

  s_arch.init();
  static TestAppUtil util;
}

TEST(touchId_confirmed_unlocksClientOnce)
{
  TestServer server;
  auto &client = server.connect();
  client.m_unlockToken = "token";

  server.moveTo(999, 400);
  CHECK_EQUAL(server.platform().m_touchIdPrompts, 1u);
  server.answerTouchId(1, true);
  CHECK_EQUAL(client.takeLog(), "enter 0,500, unlock token");

  // it takes a moment to unlock: the mouse must not ask again
  server.moveBy(1, 1);
  server.click();
  CHECK_EQUAL(server.platform().m_touchIdPrompts, 1u);
}

TEST(touchId_denied_asksAgainOnClick)
{
  TestServer server;
  auto &client = server.connect();
  client.m_unlockToken = "token";
  server.moveTo(999, 400);

  server.answerTouchId(1, false);
  server.moveBy(1, 0);
  CHECK_EQUAL(client.takeLog(), "enter 0,500, move 1,500");
  CHECK_EQUAL(server.platform().m_touchIdPrompts, 1u);

  server.click();
  CHECK_EQUAL(server.platform().m_touchIdPrompts, 2u);
}

TEST(touchId_cursorLeft_lateAnswerUnlocksNothing)
{
  TestServer server;
  auto &client = server.connect();
  client.m_unlockToken = "token";
  server.moveTo(999, 400);
  CHECK(server.platform().m_touchIdShows);

  server.moveBy(-1, 0);
  CHECK(!server.platform().m_touchIdShows);
  server.answerTouchId(1, true);

  CHECK_EQUAL(client.takeLog(), "enter 0,500, leave");
}

TEST(touchId_clientLockedAgain_oldAnswerUnlocksNothing)
{
  TestServer server;
  auto &client = server.connect();
  client.m_unlockToken = "first";
  server.moveTo(999, 400);

  server.unlockTokenChanged(client, "second");
  CHECK(!server.platform().m_touchIdShows);
  server.answerTouchId(1, true);

  CHECK_EQUAL(client.takeLog(), "enter 0,500");
}

TEST(serverUnlocked_unlocksClientWithCursor)
{
  TestServer server;
  auto &client = server.connect();
  server.platform().m_locked = true;
  server.letTimePass();
  client.m_unlockToken = "token";

  // no prompt behind the lock screen
  server.moveTo(999, 400);
  CHECK_EQUAL(server.platform().m_touchIdPrompts, 0u);

  server.platform().m_locked = false;
  server.letTimePass();
  CHECK_EQUAL(client.takeLog(), "enter 0,500, unlock token");
}
