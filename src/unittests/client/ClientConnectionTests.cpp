/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "arch/Arch.h"
#include "base/Log.h"

#include "ClientFixture.h"

// Connecting to a server, and losing it

namespace {

Arch s_arch;
Log s_log;

} // namespace

SETUP()
{
  // a password only goes to a client connected over TLS
  Settings::setValue(Settings::Security::TlsEnabled, true);

  s_arch.init();
  static TestAppUtil util;
}

TEST(hello_usableServer_answersWithSharedVersion)
{
  struct Case
  {
    const char *name;
    std::string protocol;
    int serverMinor;
    int answeredMinor;
  };
  const Case cases[] = {
      {"same version", "Synergy", int(kProtocolMinorVersion), int(kProtocolMinorVersion)},
      {"newer server", "Synergy", kProtocolMinorVersion + 1, int(kProtocolMinorVersion)},
      {"older server", "Synergy", 8, 8},
      {"oldest server", "Synergy", 6, 6},
      {"Barrier server", "Barrier", 8, 8},
  };
  for (const auto &[caseName, protocol, serverMinor, answeredMinor] : cases) {
    const test::Case named(caseName);
    const auto name = protocol;

    TestClient client;
    client.connect();
    client.receive(hello(name, 1, serverMinor));

    CHECK_EQUAL(client.connection().m_fromClient, text(hello(name, 1, answeredMinor) + text("client")));
    CHECK(client.m_client.isConnected());
    // else it hangs up on a good connection a little later
    CHECK(!client.m_client.isConnecting());
  }
}

TEST(hello_unusableServer_hangsUp)
{
  struct Case
  {
    const char *name;
    std::string protocol;
    int major;
    int minor;
  };
  const Case cases[] = {
      {"other program", "Unknown", 1, int(kProtocolMinorVersion)},
      {"other major version", "Synergy", 2, 8},
      {"too old", "Synergy", 1, 5},
  };
  for (const auto &[caseName, protocol, major, minor] : cases) {
    const test::Case named(caseName);
    TestClient client;
    client.connect();
    client.connection().m_toClient = text(hello(protocol, major, minor));
    client.m_events.dispatchEvent(Event(EventTypes::StreamInputReady, client.connection().m_socket));

    CHECK(!client.isConnectionOpen());
    CHECK_EQUAL(client.connection().m_fromClient, "");
    // the app tries again after this
    CHECK(client.m_events.hasAdded(EventTypes::ClientConnectionFailed));
  }
}

TEST(connect_serverSaysNothing_timesOut)
{
  TestClient client;
  client.connect();
  CHECK(client.isConnectionOpen());

  client.m_events.fireTimers();

  CHECK(!client.isConnectionOpen());
  CHECK(client.m_events.hasAdded(EventTypes::ClientConnectionFailed));
}

TEST(connection_lost_releasesKeysAndReports)
{
  TestClient client;
  client.connectFully();
  client.enter();
  CHECK_EQUAL(client.platform().m_timesKeysReleased, 0);

  client.loseConnection();

  // else a key held on the server stays down here
  CHECK_EQUAL(client.platform().m_timesKeysReleased, 1);
  CHECK(!client.isConnectionOpen());
  CHECK(client.m_events.hasAdded(EventTypes::ClientDisconnected));
}

TEST(receive_brokenMessage_hangsUp)
{
  TestClient client;
  client.connectFully();
  client.enter();

  // a key press with a language of 4 GB
  client.receive(kMsgDKeyDown, bigEndian16('a') + bigEndian16(0) + bigEndian16(1) + bigEndian(0xffffffff));

  CHECK_EQUAL(client.takeSent(kMsgEBad).size(), size_t{1});
  CHECK(client.platform().m_typedKeys.empty());
  CHECK(!client.isConnectionOpen());
}

TEST(suspend_whileConnected_reconnectsOnResume)
{
  TestClient client;
  client.connectFully();

  client.dispatch(EventTypes::ComputerSuspend);
  CHECK(!client.isConnectionOpen());

  client.dispatch(EventTypes::ComputerResume);
  CHECK(client.isConnectionOpen());
  CHECK_EQUAL(client.timesConnected(), size_t{2});
}

TEST(suspend_connectMeanwhile_waitsForResume)
{
  TestClient client;
  client.dispatch(EventTypes::ComputerSuspend);

  // the timer of the app that connects again goes off
  client.m_client.connect();
  CHECK_EQUAL(client.timesConnected(), size_t{0});

  client.dispatch(EventTypes::ComputerResume);
  CHECK_EQUAL(client.timesConnected(), size_t{1});
}
