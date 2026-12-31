/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2014 - 2016 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "ServerTests.h"

#include "ServerFixture.h"

void ServerTests::initTestCase()
{

  m_arch.init();
  static TestAppUtil util;
  new deskflow::core::ipc::CoreIpcServer(this); // not listening
}

void ServerTests::SwitchToComputerInfo_alloc_computer()
{
  auto actual = new Server::SwitchToComputerInfo("test");
  QCOMPARE(actual->m_computer, "test");
  delete actual;
}

void ServerTests::KeyboardBroadcastInfo_alloc_stateAndComputers()
{
  auto info = new Server::KeyboardBroadcastInfo(Server::KeyboardBroadcastInfo::State::kOn, "test");
  QCOMPARE(info->m_state, Server::KeyboardBroadcastInfo::State::kOn);
  QCOMPARE(info->m_computers, "test");
  delete info;
}

void ServerTests::input_goesOnlyToComputerWithCursor()
{
  TestServer server([](Config &config) {
    placeClientOnRight(config);
    placeClient(config, Direction::Left, "other");
  });
  auto &client = server.connect();
  auto &other = server.connect("other");

  // typed on the server itself
  server.pressKey('a');
  server.click();
  server.turnWheel(120);
  QCOMPARE(client.takeLog(), "");

  server.moveTo(999, 400);
  server.pressKey('b');
  server.releaseKey('b');
  server.click();
  server.turnWheel(120);
  QCOMPARE(client.takeLog(), "enter 0,500, key b, key up b, click, wheel 120");

  server.moveBy(-1, 0);
  client.takeLog();
  server.pressKey('c');
  QCOMPARE(client.takeLog(), "");
  QCOMPARE(other.takeLog(), "");
}

void ServerTests::keyboardBroadcast_typesOnChosenComputers()
{
  TestServer server([](Config &config) {
    placeClientOnRight(config);
    placeClient(config, Direction::Left, "other");
  });
  auto &client = server.connect();
  auto &other = server.connect("other");

  server.broadcastKeys({"*"});
  server.pressKey('a');
  server.releaseKey('a');
  QCOMPARE(client.takeLog(), "key a, key up a");
  QCOMPARE(other.takeLog(), "key a, key up a");

  server.broadcastKeys({"other"});
  server.pressKey('b');
  QCOMPARE(client.takeLog(), "");
  QCOMPARE(other.takeLog(), "key b");
}

void ServerTests::client_disconnectsWithCursor_cursorReturns()
{
  TestServer server;
  auto &client = server.connect();
  server.moveTo(999, 400);
  server.platform().m_cursor = {0, 0};

  server.disconnect(client);
  QCOMPARE(server.cursor(), "500,400");

  // and it can be used again once it is back
  auto &again = server.connect();
  server.moveTo(999, 400);
  QCOMPARE(again.takeLog(), "enter 0,500");
}

void ServerTests::client_removedFromConfig_isClosed()
{
  TestServer server;
  auto &client = server.connect();
  server.moveTo(999, 400);
  server.platform().m_cursor = {0, 0};

  server.removeClientsFromConfig();
  QCOMPARE(client.m_sent, kMsgCClose);
  QCOMPARE(server.cursor(), "500,400");

  // it does not hang up by itself
  QVERIFY(client.m_proxy != nullptr);
  server.letTimePass();
  QVERIFY(client.m_proxy == nullptr);
}

void ServerTests::client_unknownName_isRefused()
{
  TestServer server;

  auto &stranger = server.connect("stranger");

  QCOMPARE(stranger.m_sent, kMsgEUnknown);
}

void ServerTests::client_nameInUse_isRefusedAndFirstStays()
{
  TestServer server;
  auto &first = server.connect();

  auto &second = server.connect();
  QCOMPARE(second.m_sent, kMsgEBusy);
  server.disconnect(second);

  server.moveTo(999, 400);
  QCOMPARE(first.takeLog(), "enter 0,500");
  QCOMPARE(first.m_sent, "");
}

void ServerTests::clipboard_copiedOnServer_goesAlong_data()
{
  QTest::addColumn<int>("sharing");
  QTest::addColumn<int>("maximumKilobytes");
  QTest::addColumn<QString>("onClient");

  QTest::newRow("shared") << 1 << 3 << "enter 0,500, clipboard 2000";
  QTest::newRow("too large") << 1 << 1 << "enter 0,500";
  QTest::newRow("switched off") << 0 << 3 << "enter 0,500";
}

void ServerTests::clipboard_copiedOnServer_goesAlong()
{
  QFETCH(int, sharing);
  QFETCH(int, maximumKilobytes);
  QFETCH(QString, onClient);

  TestServer server([&](Config &config) {
    placeClientOnRight(config);
    config.addOption("", kOptionClipboardSharing, sharing);
    config.addOption("", kOptionClipboardSharingSize, maximumKilobytes);
  });
  auto &client = server.connect();
  server.copyOnServer(std::string(2000, 'x'));

  server.moveTo(999, 400);

  QCOMPARE(client.takeLog(), onClient);
}

void ServerTests::clipboard_copiedOnClient_arrivesOnServer()
{
  TestServer server;
  auto &client = server.connect();
  server.copyOnServer("old");
  server.moveTo(999, 400);

  server.copyOnClient(client, "new");
  // the client sends the text once the cursor left it
  server.moveBy(-1, 0);
  server.sendClipboard(client, server.lastCopy());

  QCOMPARE(server.platform().m_clipboardText, "new");
}

void ServerTests::clipboard_sentAfterNewerCopy_isIgnored()
{
  TestServer server;
  auto &client = server.connect();
  server.moveTo(999, 400);
  server.copyOnClient(client, "older");
  const auto older = server.lastCopy();
  server.moveBy(-1, 0);

  server.copyOnServer("newer");
  server.sendClipboard(client, older);

  QCOMPARE(server.platform().m_clipboardText, "newer");
}

void ServerTests::screenSaver_ends_cursorReturnsToClient()
{
  TestServer server;
  auto &client = server.connect();
  server.moveTo(999, 400);
  server.moveBy(300, 0);
  client.takeLog();

  server.setScreenSaver(true);
  server.pressKey('a');
  QCOMPARE(client.takeLog(), "leave");

  server.setScreenSaver(false);
  server.pressKey('b');
  QCOMPARE(client.takeLog(), "enter 300,500, key b");
}

void ServerTests::screenSaver_clientDisconnectsMeanwhile_staysOnServer()
{
  TestServer server;
  auto &client = server.connect();
  server.moveTo(999, 400);

  server.setScreenSaver(true);
  server.disconnect(client);
  server.setScreenSaver(false);

  auto &again = server.connect();
  server.pressKey('a');
  QCOMPARE(again.takeLog(), "");
}

QTEST_MAIN(ServerTests)
