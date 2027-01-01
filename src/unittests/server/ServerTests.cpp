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

// The server: clients, input, clipboard and screen saver

namespace {

Arch s_arch;
Log s_log;

} // namespace

SETUP()
{

  s_arch.init();
  static TestAppUtil util;
}

TEST(SwitchToComputerInfo_alloc_computer)
{
  auto actual = new Server::SwitchToComputerInfo("test");
  CHECK_EQUAL(actual->m_computer, "test");
  delete actual;
}

TEST(KeyboardBroadcastInfo_alloc_stateAndComputers)
{
  auto info = new Server::KeyboardBroadcastInfo(Server::KeyboardBroadcastInfo::State::kOn, "test");
  CHECK_EQUAL(info->m_state, Server::KeyboardBroadcastInfo::State::kOn);
  CHECK_EQUAL(info->m_computers, "test");
  delete info;
}

TEST(input_goesOnlyToComputerWithCursor)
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
  CHECK_EQUAL(client.takeLog(), "");

  server.moveTo(999, 400);
  server.pressKey('b');
  server.releaseKey('b');
  server.click();
  server.turnWheel(120);
  CHECK_EQUAL(client.takeLog(), "enter 0,500, key b, key up b, click, wheel 120");

  server.moveBy(-1, 0);
  client.takeLog();
  server.pressKey('c');
  CHECK_EQUAL(client.takeLog(), "");
  CHECK_EQUAL(other.takeLog(), "");
}

TEST(scroll_goesWholeToClientThatCanPostIt)
{
  using enum deskflow::TrackpadEventData::Source;
  using namespace std::string_literals;
  const auto whole = "DTPE\0\0\0\5event"s;
  const auto lines = "DMWM\0\0\0\x78"s;
  struct Case
  {
    const char *name;
    int minor;
    deskflow::TrackpadEventData::Source source;
    std::string sent;
  };
  const Case cases[] = {
      {"mouse wheel, this version", int(kProtocolMinorVersion), MouseWheel, whole},
      {"mouse wheel, client that ignores it as an event", 13, MouseWheel, lines},
      {"trackpad, same client", 13, Trackpad, whole},
      {"trackpad, client without gestures", 9, Trackpad, lines},
  };
  for (const auto &[caseName, minor, source, sent] : cases) {
    const test::Case named(caseName);
    TestServer server;
    auto &client = server.join(minor);
    CHECK(client.m_proxy != nullptr);
    server.moveTo(999, 400);
    client.m_sent.clear();

    server.scroll(source, "event", 120);
    CHECK_EQUAL(client.m_sent, sent);
  }
}

TEST(keyboardBroadcast_typesOnChosenComputers)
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
  CHECK_EQUAL(client.takeLog(), "key a, key up a");
  CHECK_EQUAL(other.takeLog(), "key a, key up a");

  server.broadcastKeys({"other"});
  server.pressKey('b');
  CHECK_EQUAL(client.takeLog(), "");
  CHECK_EQUAL(other.takeLog(), "key b");
}

TEST(client_disconnectsWithCursor_cursorReturns)
{
  TestServer server;
  auto &client = server.connect();
  server.moveTo(999, 400);
  server.platform().m_cursor = {0, 0};

  server.disconnect(client);
  CHECK_EQUAL(server.cursor(), "500,400");

  // and it can be used again once it is back
  auto &again = server.connect();
  server.moveTo(999, 400);
  CHECK_EQUAL(again.takeLog(), "enter 0,500");
}

TEST(client_removedFromConfig_isClosed)
{
  TestServer server;
  auto &client = server.connect();
  server.moveTo(999, 400);
  server.platform().m_cursor = {0, 0};

  server.removeClientsFromConfig();
  CHECK_EQUAL(client.m_sent, kMsgCClose);
  CHECK_EQUAL(server.cursor(), "500,400");

  // it does not hang up by itself
  CHECK(client.m_proxy != nullptr);
  server.letTimePass();
  CHECK(client.m_proxy == nullptr);
}

TEST(client_unknownName_isRefused)
{
  TestServer server;

  auto &stranger = server.connect("stranger");

  CHECK_EQUAL(stranger.m_sent, kMsgEUnknown);
}

TEST(client_nameInUse_isRefusedAndFirstStays)
{
  TestServer server;
  auto &first = server.connect();

  auto &second = server.connect();
  CHECK_EQUAL(second.m_sent, kMsgEBusy);
  server.disconnect(second);

  server.moveTo(999, 400);
  CHECK_EQUAL(first.takeLog(), "enter 0,500");
  CHECK_EQUAL(first.m_sent, "");
}

TEST(clipboard_copiedOnServer_goesAlong)
{
  struct Case
  {
    const char *name;
    int sharing;
    int maximumKilobytes;
    const char *onClient;
  };
  const Case cases[] = {
      {"shared", 1, 3, "enter 0,500, clipboard 2000"},
      {"too large", 1, 1, "enter 0,500"},
      {"switched off", 0, 3, "enter 0,500"},
  };
  for (const auto &[caseName, sharing, maximumKilobytes, onClient] : cases) {
    const test::Case named(caseName);
    TestServer server([&](Config &config) {
      placeClientOnRight(config);
      config.addOption("", kOptionClipboardSharing, sharing);
      config.addOption("", kOptionClipboardSharingSize, maximumKilobytes);
    });
    auto &client = server.connect();
    server.copyOnServer(std::string(2000, 'x'));

    server.moveTo(999, 400);

    CHECK_EQUAL(client.takeLog(), onClient);
  }
}

TEST(clipboard_copiedOnClient_arrivesOnServer)
{
  TestServer server;
  auto &client = server.connect();
  server.copyOnServer("old");
  server.moveTo(999, 400);

  server.copyOnClient(client, "new");
  // the client sends the text once the cursor left it
  server.moveBy(-1, 0);
  server.sendClipboard(client, server.lastCopy());

  CHECK_EQUAL(server.platform().m_clipboardText, "new");
}

TEST(clipboard_sentAfterNewerCopy_isIgnored)
{
  TestServer server;
  auto &client = server.connect();
  server.moveTo(999, 400);
  server.copyOnClient(client, "older");
  const auto older = server.lastCopy();
  server.moveBy(-1, 0);

  server.copyOnServer("newer");
  server.sendClipboard(client, older);

  CHECK_EQUAL(server.platform().m_clipboardText, "newer");
}

TEST(screenSaver_ends_cursorReturnsToClient)
{
  TestServer server;
  auto &client = server.connect();
  server.moveTo(999, 400);
  server.moveBy(300, 0);
  client.takeLog();

  server.setScreenSaver(true);
  server.pressKey('a');
  CHECK_EQUAL(client.takeLog(), "leave");

  server.setScreenSaver(false);
  server.pressKey('b');
  CHECK_EQUAL(client.takeLog(), "enter 300,500, key b");
}

TEST(screenSaver_clientDisconnectsMeanwhile_staysOnServer)
{
  TestServer server;
  auto &client = server.connect();
  server.moveTo(999, 400);

  server.setScreenSaver(true);
  server.disconnect(client);
  server.setScreenSaver(false);

  auto &again = server.connect();
  server.pressKey('a');
  CHECK_EQUAL(again.takeLog(), "");
}
