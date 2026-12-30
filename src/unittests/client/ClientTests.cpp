/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "ClientTests.h"

#include "../deskflow/FakeEventQueue.h"
#include "../deskflow/FakePlatformComputer.h"
#include "client/Client.h"
#include "common/Settings.h"
#include "deskflow/AppUtil.h"
#include "deskflow/Computer.h"
#include "deskflow/KeyTypes.h"
#include "deskflow/ProtocolTypes.h"
#include "deskflow/ipc/CoreIpcServer.h"
#include "net/IDataSocket.h"
#include "net/ISocketFactory.h"
#include "net/NetworkAddress.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace {

const std::string kPassword = "secret";

class TestAppUtil : public AppUtil
{
public:
  int run() override
  {
    return 0;
  }

  std::vector<std::string> getKeyboardLayoutList() override
  {
    return {"en"};
  }

  std::string getCurrentLanguageCode() override
  {
    return "en";
  }
};

std::string bigEndian(uint32_t value)
{
  return {
      static_cast<char>(value >> 24), static_cast<char>(value >> 16), static_cast<char>(value >> 8),
      static_cast<char>(value)
  };
}

//! The server's end of the connection
class FakeSocket : public IDataSocket
{
public:
  explicit FakeSocket(const IEventQueue *events) : IDataSocket(events)
  {
  }

  std::string m_toClient;
  std::string m_fromClient;

  void connect(const NetworkAddress &) override
  {
  }
  void bind(const NetworkAddress &) override
  {
  }
  void close() override
  {
  }
  void *getEventTarget() const override
  {
    return const_cast<FakeSocket *>(this);
  }
  bool isFatal() const override
  {
    return false;
  }
  uint32_t read(void *buffer, uint32_t size) override
  {
    size = static_cast<uint32_t>(std::min<size_t>(size, m_toClient.size()));
    if (buffer != nullptr) {
      std::memcpy(buffer, m_toClient.data(), size);
    }
    m_toClient.erase(0, size);
    return size;
  }
  void write(const void *buffer, uint32_t size) override
  {
    m_fromClient.append(static_cast<const char *>(buffer), size);
  }
  void flush() override
  {
  }
  void shutdownInput() override
  {
  }
  void shutdownOutput() override
  {
  }
  bool isReady() const override
  {
    return !m_toClient.empty();
  }
  uint32_t getSize() const override
  {
    return static_cast<uint32_t>(m_toClient.size());
  }
};

class FakeSocketFactory : public ISocketFactory
{
public:
  explicit FakeSocketFactory(IEventQueue *events) : m_events(events)
  {
  }

  mutable FakeSocket *m_socket = nullptr;

  IDataSocket *create(IArchNetwork::AddressFamily, SecurityLevel) const override
  {
    m_socket = new FakeSocket(m_events);
    return m_socket;
  }
  IListenSocket *createListen(IArchNetwork::AddressFamily, SecurityLevel) const override
  {
    return nullptr;
  }

private:
  IEventQueue *m_events;
};

//! A client on a locked Mac, connected to a server that can unlock it
class LockedClient
{
public:
  LockedClient()
      : m_platform(new FakePlatformComputer(&m_events, false)),
        m_factory(new FakeSocketFactory(&m_events)),
        m_computer(m_platform, &m_events),
        m_client(&m_events, "client", NetworkAddress("127.0.0.1", 24800), m_factory, &m_computer)
  {
    m_platform->m_locked = true;
    m_platform->m_unlockPassword = kPassword;

    m_client.connect();
    m_events.dispatchEvent(Event(EventTypes::DataSocketSecureConnected, m_factory->m_socket));
    receive(std::string("Synergy") + '\0' + '\1' + '\0' + '\x0d'); // protocol 1.13
    receive(kMsgDSetOptions, bigEndian(0));
  }

  //! The server confirms Touch ID, with the token the client just sent it.
  bool unlock()
  {
    // "LKST", the state, then the token as a string
    const auto message = m_factory->m_socket->m_fromClient.rfind("LKST");
    if (message == std::string::npos) {
      return false;
    }
    const auto token = m_factory->m_socket->m_fromClient.substr(message + 9, 32);
    receive(kMsgCScreenUnlock, bigEndian(static_cast<uint32_t>(token.size())) + token);
    return token.size() == 32;
  }

  //! Let the client type until \p keys were typed or it had time for them all.
  void type(size_t keys)
  {
    // typing starts a second after the unlock request
    const double end = Arch::time() + 1.2;
    while (Arch::time() < end && m_platform->m_typedKeys.size() < keys) {
      m_events.fireTimers();
      QTest::qSleep(5);
    }
  }

  FakePlatformComputer &platform()
  {
    return *m_platform;
  }

private:
  //! \p format is a message format, of which the code is sent.
  void receive(const char *format, const std::string &arguments)
  {
    receive(std::string(format, 4) + arguments);
  }

  void receive(const std::string &message)
  {
    m_factory->m_socket->m_toClient += bigEndian(static_cast<uint32_t>(message.size())) + message;
    m_events.dispatchEvent(Event(EventTypes::StreamInputReady, m_factory->m_socket));
  }

  FakeEventQueue m_events;
  FakePlatformComputer *m_platform; // owned by m_computer
  FakeSocketFactory *m_factory;     // owned by m_client
  deskflow::Computer m_computer;
  Client m_client;
};

std::vector<KeyID> passwordKeys()
{
  std::vector<KeyID> keys(kPassword.begin(), kPassword.end());
  keys.push_back(kKeyReturn);
  return keys;
}

} // namespace

void ClientTests::initTestCase()
{
  // keep away from the settings of an installed Orbit
  QVERIFY(m_settingsDir.isValid());
  qputenv("XDG_CONFIG_HOME", m_settingsDir.path().toUtf8());
  qputenv("XDG_STATE_HOME", m_settingsDir.path().toUtf8());
  // a password only goes to a client connected over TLS
  Settings::setValue(Settings::Security::TlsEnabled, true);

  m_arch.init();
  static TestAppUtil util;
  new deskflow::core::ipc::CoreIpcServer(this); // not listening
}

void ClientTests::unlockScreen_staysLocked_typesPassword()
{
  LockedClient client;
  QVERIFY(client.unlock());

  client.type(passwordKeys().size());

  QCOMPARE(client.platform().m_typedKeys, passwordKeys());
  QCOMPARE(client.platform().m_clicks, 1);
}

void ClientTests::unlockScreen_unlockedBeforeTyping_typesNothing()
{
  LockedClient client;
  QVERIFY(client.unlock());

  // Touch ID or a watch on the client itself, while its display wakes
  client.platform().m_locked = false;
  client.type(1);

  // it would go to whatever app is in front
  QVERIFY(client.platform().m_typedKeys.empty());
  QCOMPARE(client.platform().m_clicks, 0);
}

void ClientTests::unlockScreen_unlockedWhileTyping_stopsTyping()
{
  LockedClient client;
  QVERIFY(client.unlock());

  client.type(2);
  client.platform().m_locked = false;
  client.type(passwordKeys().size());

  QCOMPARE(client.platform().m_typedKeys.size(), size_t{2});
}

QTEST_MAIN(ClientTests)
