/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2014 - 2016 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include "../deskflow/FakeEventQueue.h"
#include "../deskflow/FakePlatformComputer.h"
#include "common/Settings.h"
#include "deskflow/AppUtil.h"
#include "deskflow/Computer.h"
#include "deskflow/OptionTypes.h"
#include "deskflow/ProtocolTypes.h"
#include "deskflow/ProtocolUtil.h"
#include "deskflow/ScreenUnlock.h"
#include "deskflow/TrackpadEvent.h"
#include "deskflow/ipc/CoreIpcServer.h"
#include "io/IStream.h"
#include "server/ClientProxy.h"
#include "server/ClientProxyUnknown.h"
#include "server/PrimaryClient.h"
#include "server/config/Config.h"
#include "server/core/Server.h"

#include "base/FinalAction.h"

#include <algorithm>
#include <cstring>
#include <deque>
#include <format>
#include <functional>
#include <set>
#include <string>
#include <utility>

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

//! What a test sees of a client, also after the server deleted it
struct FakeClient
{
  std::string m_name;
  int32_t m_width = 0;
  int32_t m_height = 0;

  //! what is on its clipboard, and the token to unlock it while it is locked
  std::string m_clipboardText;
  std::string m_unlockToken;

  //! the messages the server sent to it directly, and those it sends
  std::string m_sent;
  std::string m_toServer;
  ClientProxy *m_proxy = nullptr;

  //! What the client was told to do since the last call, as "enter 0,500, key a"
  std::string takeLog()
  {
    return std::exchange(m_log, {});
  }

  void log(const std::string &message)
  {
    m_log += (m_log.empty() ? "" : ", ") + message;
  }

  std::string m_log;
};

class FakeStream : public deskflow::IStream
{
public:
  FakeStream(std::string &written, std::string &toRead) : m_written(written), m_toRead(toRead)
  {
  }

  void close() override
  {
  }
  uint32_t read(void *buffer, uint32_t size) override
  {
    const auto count = std::min(size, static_cast<uint32_t>(m_toRead.size()));
    if (buffer != nullptr) {
      std::memcpy(buffer, m_toRead.data(), count);
    }
    m_toRead.erase(0, count);
    return count;
  }
  void write(const void *buffer, uint32_t size) override
  {
    m_written.append(static_cast<const char *>(buffer), size);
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
  void *getEventTarget() const override
  {
    return const_cast<FakeStream *>(this);
  }
  bool isReady() const override
  {
    return false;
  }
  uint32_t getSize() const override
  {
    return 0;
  }

private:
  std::string &m_written;
  std::string &m_toRead;
};

//! The server's side of the connection to a FakeClient
class FakeClientProxy : public ClientProxy
{
public:
  explicit FakeClientProxy(FakeClient &client)
      : ClientProxy(client.m_name, new FakeStream(client.m_sent, client.m_toServer)),
        m_client(client)
  {
    m_client.m_proxy = this;
  }
  ~FakeClientProxy() override
  {
    m_client.m_proxy = nullptr;
  }

  bool getClipboard(ClipboardID id, IClipboard *clipboard) const override
  {
    if (id != kClipboardClipboard || !clipboard->open(0)) {
      return false;
    }
    clipboard->empty();
    clipboard->add(IClipboard::Format::Text, m_client.m_clipboardText);
    clipboard->close();
    return true;
  }
  void getShape(int32_t &x, int32_t &y, int32_t &width, int32_t &height) const override
  {
    x = 0;
    y = 0;
    width = m_client.m_width;
    height = m_client.m_height;
  }
  void getCursorPos(int32_t &x, int32_t &y) const override
  {
    x = m_client.m_width / 2;
    y = m_client.m_height / 2;
  }
  void enter(int32_t x, int32_t y, uint32_t, KeyModifierMask, bool) override
  {
    log(std::format("enter {},{}", x, y));
  }
  bool leave() override
  {
    log("leave");
    return true;
  }
  void setClipboard(ClipboardID id, const IClipboard *clipboard) override
  {
    // as the real one: only what the client does not have yet
    if (id == kClipboardClipboard && m_clipboardDirty && clipboard->open(0)) {
      m_clipboardDirty = false;
      if (clipboard->has(IClipboard::Format::Text)) {
        log(std::format("clipboard {}", clipboard->get(IClipboard::Format::Text).size()));
      }
      clipboard->close();
    }
  }
  void grabClipboard(ClipboardID id) override
  {
    setClipboardDirty(id, true);
  }
  void setClipboardDirty(ClipboardID id, bool dirty) override
  {
    if (id == kClipboardClipboard) {
      m_clipboardDirty = dirty;
    }
  }
  void keyDown(KeyID id, KeyModifierMask, KeyButton, const std::string &) override
  {
    log(std::format("key {}", static_cast<char>(id)));
  }
  void keyRepeat(KeyID, KeyModifierMask, int32_t, KeyButton, const std::string &) override
  {
  }
  void keyUp(KeyID id, KeyModifierMask, KeyButton) override
  {
    log(std::format("key up {}", static_cast<char>(id)));
  }
  void mouseDown(ButtonID) override
  {
    log("click");
  }
  void mouseUp(ButtonID) override
  {
  }
  void mouseMove(int32_t x, int32_t y) override
  {
    log(std::format("move {},{}", x, y));
  }
  void mouseRelativeMove(int32_t x, int32_t y) override
  {
    log(std::format("move by {},{}", x, y));
  }
  void mouseWheel(int32_t, int32_t yDelta) override
  {
    log(std::format("wheel {}", yDelta));
  }
  void screensaver(bool) override
  {
  }
  void resetOptions() override
  {
  }
  void setOptions(const OptionsList &) override
  {
  }
  void sendDragInfo(uint32_t, const char *, size_t) override
  {
  }
  void fileChunkSending(uint8_t, char *, size_t) override
  {
  }
  std::string getSecureInputApp() const override
  {
    return {};
  }
  void secureInputNotification(const std::string &) const override
  {
  }
  std::string screenUnlockToken() const override
  {
    return m_client.m_unlockToken;
  }
  void unlockScreen(const std::string &token) override
  {
    log(std::format("unlock {}", token));
  }

private:
  void log(const std::string &message)
  {
    m_client.log(message);
  }

  FakeClient &m_client;
  bool m_clipboardDirty = true;
};

using Config = deskflow::server::Config;

//! Puts \p client on the \p side of the server, over the whole edge
inline void placeClient(Config &config, Direction side, const std::string &client)
{
  const auto back = side == Direction::Left    ? Direction::Right
                    : side == Direction::Right ? Direction::Left
                    : side == Direction::Top   ? Direction::Bottom
                                               : Direction::Top;
  config.addComputer(client);
  config.connect("server", side, 0.0f, 1.0f, client, 0.0f, 1.0f);
  config.connect(client, back, 0.0f, 1.0f, "server", 0.0f, 1.0f);
}

inline void placeClientOnRight(Config &config)
{
  placeClient(config, Direction::Right, "client");
}

//! A server of 1000x800, with the cursor on it
class TestServer
{
public:
  explicit TestServer(const std::function<void(Config &)> &configure = placeClientOnRight)
      : m_platform(new FakePlatformComputer(&m_events, true)),
        m_computer(m_platform, &m_events),
        m_primaryClient("server", &m_computer),
        m_config(&m_events),
        m_server(configured(m_config, configure), &m_primaryClient, &m_computer, &m_events)
  {
  }

  ~TestServer()
  {
    for (auto &client : m_clients) {
      disconnect(client);
    }
  }

  //! Connects a client of 1600x1000, another size than the server.
  FakeClient &connect(const std::string &name = "client")
  {
    auto &client = m_clients.emplace_back();
    client.m_name = name;
    client.m_width = 1600;
    client.m_height = 1000;
    m_server.adoptClient(new FakeClientProxy(client));
    return client;
  }

  //! Connects a client that speaks protocol 1.\p minor, by its hello. It has
  //! the real proxy for that version, or none if the server refuses it.
  FakeClient &join(int minor)
  {
    auto &client = m_clients.emplace_back();
    client.m_name = "client";

    auto *stream = new FakeStream(client.m_sent, client.m_toServer);
    ClientProxyUnknown greeting(stream, 30, &m_server, &m_events);
    FakeStream fromClient(client.m_toServer, client.m_sent);
    const auto helloBack = m_server.protocolString() + "%2i%2i%s";
    ProtocolUtil::writef(&fromClient, helloBack.c_str(), 1, minor, &client.m_name);
    m_events.dispatchEvent(Event(EventTypes::StreamInputReady, stream));
    ProtocolUtil::writef(&fromClient, kMsgDInfo, 0, 0, 1600, 1000, 0, 800, 500);
    m_events.dispatchEvent(Event(EventTypes::StreamInputReady, stream));
    m_events.dispatchAdded();

    client.m_proxy = greeting.orphanClientProxy();
    if (client.m_proxy != nullptr) {
      m_server.adoptClient(client.m_proxy);
    }
    return client;
  }

  //! The connection to \p client is gone: the server deletes its proxy.
  void disconnect(FakeClient &client)
  {
    if (client.m_proxy != nullptr) {
      m_events.dispatchEvent(Event(EventTypes::ClientProxyDisconnected, client.m_proxy));
    }
  }

  //! Move the mouse with the cursor on the server, to \p x, \p y.
  void moveTo(int32_t x, int32_t y)
  {
    IPrimaryComputer::MotionInfo position{x, y};
    send(EventTypes::PrimaryComputerMotionOnPrimary, m_primaryClient.getEventTarget(), &position);
  }

  //! Move the mouse with the cursor on a client.
  void moveBy(int32_t x, int32_t y)
  {
    IPrimaryComputer::MotionInfo distance{x, y};
    send(EventTypes::PrimaryComputerMotionOnSecondary, m_primaryClient.getEventTarget(), &distance);
  }

  void pressKey(char key)
  {
    sendKey(EventTypes::KeyStateKeyDown, key);
  }

  void releaseKey(char key)
  {
    sendKey(EventTypes::KeyStateKeyUp, key);
  }

  void click()
  {
    IPrimaryComputer::ButtonInfo button(kButtonLeft, 0);
    send(EventTypes::PrimaryComputerButtonDown, m_primaryClient.getEventTarget(), &button);
    send(EventTypes::PrimaryComputerButtonUp, m_primaryClient.getEventTarget(), &button);
  }

  void turnWheel(int32_t distance)
  {
    IPrimaryComputer::WheelInfo wheel{0, distance};
    send(EventTypes::PrimaryComputerWheel, m_primaryClient.getEventTarget(), &wheel);
  }

  //! Scroll with the cursor on a client: \p event is the scroll as macOS made it
  void scroll(deskflow::TrackpadEventData::Source source, const std::string &event, int32_t distance)
  {
    using Data = deskflow::TrackpadEventData;
    const Event scrolled(
        EventTypes::PrimaryComputerTrackpadEvent, m_primaryClient.getEventTarget(),
        new Data(event, Data::Wheel{0, distance}, source)
    );
    m_events.dispatchEvent(scrolled);
    Event::deleteData(scrolled);
  }

  void lockCursor(bool locked)
  {
    using Info = Server::LockCursorToComputerInfo;
    Info info(locked ? Info::kOn : Info::kOff);
    send(EventTypes::ServerLockCursorToComputer, m_config.getInputFilter(), &info);
  }

  void switchTo(const std::string &computer)
  {
    Server::SwitchToComputerInfo info(computer);
    send(EventTypes::ServerSwitchToComputer, m_config.getInputFilter(), &info);
  }

  void broadcastKeys(const std::set<std::string> &computers)
  {
    using Info = Server::KeyboardBroadcastInfo;
    Info info(Info::kOn, IKeyState::KeyInfo::join(computers));
    send(EventTypes::ServerKeyboardBroadcast, m_config.getInputFilter(), &info);
  }

  void setScreenSaver(bool active)
  {
    const auto type = active ? EventTypes::PrimaryScreenSaverActivated : EventTypes::PrimaryScreenSaverDeactivated;
    m_events.dispatchEvent(Event(type, m_primaryClient.getEventTarget()));
  }

  void answerTouchId(uint32_t prompt, bool confirmed)
  {
    using Answer = deskflow::screenunlock::UserAuthenticationData;
    const Event event(
        EventTypes::PrimaryComputerUserAuthenticated, m_primaryClient.getEventTarget(), new Answer(prompt, confirmed)
    );
    m_events.dispatchEvent(event);
    Event::deleteData(event);
  }

  //! Text is copied on the server while the cursor is there.
  void copyOnServer(const std::string &text)
  {
    m_platform->m_clipboardText = text;
    grabClipboard(m_primaryClient.getEventTarget());
  }

  //! Text is copied on \p client; the client sends it later (sendClipboard).
  void copyOnClient(FakeClient &client, const std::string &text)
  {
    client.m_clipboardText = text;
    grabClipboard(client.m_proxy->getEventTarget());
  }

  //! The number of the last copy, which the client sends along with the text
  uint32_t lastCopy() const
  {
    return m_clipboardNumber;
  }

  void sendClipboard(FakeClient &client, uint32_t copy)
  {
    IComputer::ClipboardInfo info{kClipboardClipboard, copy};
    send(EventTypes::ClipboardChanged, client.m_proxy->getEventTarget(), &info);
  }

  bool isWaitingToSwitch() const
  {
    return m_events.hasTimer(&m_server);
  }

  void endSwitchDelay()
  {
    m_events.dispatchEvent(Event(EventTypes::Timer, &m_server));
  }

  //! Fire the timers, as when the time they all wait for passed.
  void letTimePass()
  {
    m_events.fireTimers();
  }

  //! The configuration is loaded again while the server runs, without clients.
  void removeClientsFromConfig()
  {
    Config serverOnly(&m_events);
    serverOnly.addComputer("server");
    m_config = serverOnly;
    m_server.setConfig(m_config);
  }

  void unlockTokenChanged(FakeClient &client, const std::string &token)
  {
    client.m_unlockToken = token;
    m_server.clientScreenLockChanged(client.m_proxy);
  }

  FakePlatformComputer &platform()
  {
    return *m_platform;
  }

  //! Where the server put its own cursor, as "998,400"
  std::string cursor() const
  {
    return std::format("{},{}", m_platform->m_cursor.first, m_platform->m_cursor.second);
  }

private:
  static Config &configured(Config &config, const std::function<void(Config &)> &configure)
  {
    config.addComputer("server");
    configure(config);
    return config;
  }

  void send(EventTypes type, void *target, void *data)
  {
    m_events.dispatchEvent(Event(type, target, data, Event::EventFlags::DontFreeData));
  }

  void sendKey(EventTypes type, char key)
  {
    IPlatformComputer::KeyInfo info{};
    info.m_key = static_cast<KeyID>(key);
    info.m_button = 1;
    info.m_count = 1;
    send(type, m_primaryClient.getEventTarget(), &info);
  }

  void grabClipboard(void *computer)
  {
    IComputer::ClipboardInfo info{kClipboardClipboard, ++m_clipboardNumber};
    send(EventTypes::ClipboardGrabbed, computer, &info);
  }

  uint32_t m_clipboardNumber = 10;
  std::deque<FakeClient> m_clients;
  FakeEventQueue m_events;
  FakePlatformComputer *m_platform; // owned by m_computer
  deskflow::Computer m_computer;
  PrimaryClient m_primaryClient;
  Config m_config;
  Server m_server;
};

inline void withSwitchDelay(Config &config)
{
  placeClientOnRight(config);
  config.addOption("", kOptionComputerSwitchDelay, 250);
}
