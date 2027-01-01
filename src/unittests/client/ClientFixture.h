/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include "../deskflow/FakeEventQueue.h"
#include "../deskflow/FakePlatformComputer.h"
#include "client/core/Client.h"
#include "common/Settings.h"
#include "deskflow/AppUtil.h"
#include "deskflow/Clipboard.h"
#include "deskflow/Computer.h"
#include "deskflow/KeyTypes.h"
#include "deskflow/OptionTypes.h"
#include "deskflow/ProtocolTypes.h"
#include "deskflow/ipc/CoreIpcServer.h"
#include "net/IDataSocket.h"
#include "net/ISocketFactory.h"
#include "net/NetworkAddress.h"

#include "base/FinalAction.h"

#include <algorithm>
#include <cstring>
#include <deque>
#include <string>
#include <utility>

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

inline std::string bigEndian(uint32_t value)
{
  return {
      static_cast<char>(value >> 24), static_cast<char>(value >> 16), static_cast<char>(value >> 8),
      static_cast<char>(value)
  };
}

inline std::string bigEndian16(uint16_t value)
{
  return bigEndian(value).substr(2);
}

//! A string as it goes over the network
inline std::string text(const std::string &value)
{
  return bigEndian(static_cast<uint32_t>(value.size())) + value;
}

inline std::string hello(const std::string &protocol, int major, int minor)
{
  return protocol + bigEndian16(static_cast<uint16_t>(major)) + bigEndian16(static_cast<uint16_t>(minor));
}

//! The bytes of a connection, also after the client deleted its socket
struct Connection
{
  std::string m_toClient;
  std::string m_fromClient;
  void *m_socket = nullptr;
};

class FakeSocket : public IDataSocket
{
public:
  FakeSocket(const IEventQueue *events, Connection &connection) : IDataSocket(events), m_connection(connection)
  {
    m_connection.m_socket = this;
  }
  ~FakeSocket() override
  {
    m_connection.m_socket = nullptr;
  }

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
    size = static_cast<uint32_t>(std::min<size_t>(size, m_connection.m_toClient.size()));
    if (buffer != nullptr) {
      std::memcpy(buffer, m_connection.m_toClient.data(), size);
    }
    m_connection.m_toClient.erase(0, size);
    return size;
  }
  void write(const void *buffer, uint32_t size) override
  {
    m_connection.m_fromClient.append(static_cast<const char *>(buffer), size);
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
    return !m_connection.m_toClient.empty();
  }
  uint32_t getSize() const override
  {
    return static_cast<uint32_t>(m_connection.m_toClient.size());
  }

private:
  Connection &m_connection;
};

class FakeSocketFactory : public ISocketFactory
{
public:
  FakeSocketFactory(IEventQueue *events, std::deque<Connection> &connections)
      : m_events(events),
        m_connections(connections)
  {
  }

  IDataSocket *create(IArchNetwork::AddressFamily, SecurityLevel) const override
  {
    return new FakeSocket(m_events, m_connections.emplace_back());
  }
  IListenSocket *createListen(IArchNetwork::AddressFamily, SecurityLevel) const override
  {
    return nullptr;
  }

private:
  IEventQueue *m_events;
  std::deque<Connection> &m_connections;
};

//! A client, with the test as its server
class TestClient
{
public:
  TestClient()
      : m_platform(new FakePlatformComputer(&m_events, false)),
        m_computer(m_platform, &m_events),
        m_client(
            &m_events, "client", NetworkAddress("127.0.0.1", 24800), new FakeSocketFactory(&m_events, m_connections),
            &m_computer
        )
  {
  }

  //! Connects, up to the server's hello.
  void connect()
  {
    m_client.connect();
    const bool tls = Settings::value(Settings::Security::TlsEnabled).toBool();
    dispatchForSocket(tls ? EventTypes::DataSocketSecureConnected : EventTypes::DataSocketConnected);
  }

  //! Connects, and the server accepts it.
  void connectFully(int minorVersion = kProtocolMinorVersion)
  {
    connect();
    receive(hello("Synergy", 1, minorVersion));
    receive(kMsgDSetOptions, bigEndian(0));
  }

  //! \p format is a message format, of which the code is sent.
  void receive(const char *format, const std::string &arguments = {})
  {
    receive(std::string(format, 4) + arguments);
  }

  void receive(const std::string &message)
  {
    receiveTogether({message});
  }

  //! The messages arrive in one go, as when the client was busy.
  void receiveTogether(const std::vector<std::string> &messages)
  {
    for (const auto &message : messages) {
      connection().m_toClient += text(message);
    }
    dispatchForSocket(EventTypes::StreamInputReady);
    m_events.dispatchAdded();
  }

  void enter()
  {
    receive(kMsgCEnter, bigEndian16(10) + bigEndian16(20) + bigEndian(7) + bigEndian16(0));
  }

  void leave()
  {
    receive(kMsgCLeave);
  }

  //! What the client sent with the code of \p format since the last call
  std::vector<std::string> takeSent(const char *format)
  {
    std::vector<std::string> arguments;
    std::string others;
    std::string &all = connection().m_fromClient;
    while (!all.empty()) {
      uint32_t size = 0;
      for (int i = 0; i < 4; ++i) {
        size = size << 8 | static_cast<uint8_t>(all[i]);
      }
      const auto message = all.substr(4, size);
      all.erase(0, 4 + size);
      if (message.substr(0, 4) == std::string(format, 4)) {
        arguments.push_back(message.substr(4));
      } else {
        others += text(message);
      }
    }
    all = others;
    return arguments;
  }

  //! The text of the clipboard the client sent since the last call
  std::string takeSentClipboard()
  {
    std::string data;
    for (const auto &chunk : takeSent(kMsgDClipboard)) {
      // the clipboard, a number, the kind of chunk, then its data as a string
      if (chunk[5] == ChunkType::DataChunk) {
        data += chunk.substr(10);
      }
    }
    if (data.empty()) {
      return {};
    }
    Clipboard clipboard;
    clipboard.unmarshall(data, 0);
    clipboard.open(0);
    return clipboard.get(IClipboard::Format::Text);
  }

  //! Text is copied on the client.
  void copy(const std::string &copied)
  {
    m_platform->m_clipboardText = copied;
    IComputer::ClipboardInfo info{kClipboardClipboard, 0};
    dispatch(EventTypes::ClipboardGrabbed, &info);
  }

  void dispatch(EventTypes type, void *data = nullptr)
  {
    m_events.dispatchEvent(Event(type, m_client.getEventTarget(), data, Event::EventFlags::DontFreeData));
  }

  void loseConnection()
  {
    dispatchForSocket(EventTypes::SocketDisconnected);
  }

  bool isConnectionOpen() const
  {
    return !m_connections.empty() && m_connections.back().m_socket != nullptr;
  }

  Connection &connection()
  {
    return m_connections.back();
  }

  size_t timesConnected() const
  {
    return m_connections.size();
  }

  FakePlatformComputer &platform()
  {
    return *m_platform;
  }

  FakeEventQueue m_events;

private:
  void dispatchForSocket(EventTypes type)
  {
    m_events.dispatchEvent(Event(type, connection().m_socket));
  }

  std::deque<Connection> m_connections;
  FakePlatformComputer *m_platform; // owned by m_computer
  deskflow::Computer m_computer;

public:
  Client m_client;
};

//! A client on a locked Mac, connected to a server that can unlock it
class LockedClient : public TestClient
{
public:
  LockedClient()
  {
    platform().m_locked = true;
    platform().m_unlockPassword = kPassword;
    connectFully();
    // the state, then the token as a string
    const auto states = takeSent(kMsgDScreenLockState);
    if (!states.empty() && states.back().size() == 37) {
      m_token = states.back().substr(5);
    }
  }

  //! The server confirms Touch ID.
  void unlock(const std::string &token)
  {
    receive(kMsgCScreenUnlock, text(token));
  }

  //! Let the client type until \p keys were typed or it had time for them all.
  void type(size_t keys)
  {
    // typing starts a second after the unlock request
    const double end = Arch::time() + 1.2;
    while (Arch::time() < end && platform().m_typedKeys.size() < keys) {
      m_events.fireTimers();
      test::wait(std::chrono::milliseconds(5));
    }
  }

  //! The token the client offered
  std::string m_token;
};

inline std::vector<KeyID> passwordKeys()
{
  std::vector<KeyID> keys(kPassword.begin(), kPassword.end());
  keys.push_back(kKeyReturn);
  return keys;
}
