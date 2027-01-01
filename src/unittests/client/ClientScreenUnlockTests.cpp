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

// Unlocking this Mac for the server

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

TEST(unlockScreen_notPossible_isNotOffered)
{
  struct Case
  {
    const char *name;
    bool tls;
    std::string password;
    int serverMinor;
    int messages;
  };
  const Case cases[] = {
      {"no TLS", false, "secret", int(kProtocolMinorVersion), 1},
      {"no password stored", true, "", int(kProtocolMinorVersion), 1},
      {"server that does not know it", true, "secret", 12, 0},
  };
  for (const auto &[caseName, tls, password, serverMinor, messages] : cases) {
    const test::Case named(caseName);
    Settings::setValue(Settings::Security::TlsEnabled, tls);
    const auto cleanup = deskflow::finally([] { Settings::setValue(Settings::Security::TlsEnabled, true); });
    TestClient client;
    client.platform().m_locked = true;
    client.platform().m_unlockPassword = password;
    client.connectFully(serverMinor);

    // locked, and no token to unlock it with
    const std::vector<std::string> expected(messages, '\1' + text(""));
    CHECK_EQUAL(client.takeSent(kMsgDScreenLockState), expected);
  }
}

TEST(unlockScreen_staysLocked_typesPassword)
{
  LockedClient client;
  client.unlock(client.m_token);

  client.type(passwordKeys().size());

  CHECK_EQUAL(client.platform().m_typedKeys, passwordKeys());
  CHECK_EQUAL(client.platform().m_clicks, 1);
}

TEST(unlockScreen_wrongOrUsedToken_isIgnored)
{
  LockedClient client;
  CHECK_EQUAL(client.m_token.size(), size_t{32});

  client.unlock("");
  client.unlock(std::string(32, '0'));
  CHECK_EQUAL(client.platform().m_timesWoken, 0);

  client.unlock(client.m_token);
  client.unlock(client.m_token);
  CHECK_EQUAL(client.platform().m_timesWoken, 1);
}

TEST(unlockScreen_unlockedBeforeTyping_typesNothing)
{
  LockedClient client;
  client.unlock(client.m_token);
  CHECK_EQUAL(client.platform().m_timesWoken, 1);

  // Touch ID or a watch on the client itself, while its display wakes
  client.platform().m_locked = false;
  client.type(1);

  // it would go to whatever app is in front
  CHECK(client.platform().m_typedKeys.empty());
  CHECK_EQUAL(client.platform().m_clicks, 0);
}

TEST(unlockScreen_unlockedWhileTyping_stopsTyping)
{
  LockedClient client;
  client.unlock(client.m_token);

  client.type(2);
  client.platform().m_locked = false;
  client.type(passwordKeys().size());

  CHECK_EQUAL(client.platform().m_typedKeys.size(), size_t{2});
}

TEST(unlockScreen_connectionLostWhileTyping_stopsTyping)
{
  LockedClient client;
  client.unlock(client.m_token);

  client.type(2);
  client.loseConnection();
  client.m_events.fireTimers();

  CHECK_EQUAL(client.platform().m_typedKeys.size(), size_t{2});
}
