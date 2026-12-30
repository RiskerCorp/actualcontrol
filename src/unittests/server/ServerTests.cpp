/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2014 - 2016 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "ServerTests.h"

#include "../deskflow/FakeEventQueue.h"
#include "../deskflow/FakePlatformComputer.h"
#include "deskflow/AppUtil.h"
#include "deskflow/Computer.h"
#include "deskflow/ipc/CoreIpcServer.h"
#include "server/BaseClientProxy.h"
#include "server/Config.h"
#include "server/PrimaryClient.h"
#include "server/Server.h"

#include <string>
#include <vector>

namespace {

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

//! A connected client that counts how often the cursor enters it
class FakeClientProxy : public BaseClientProxy
{
public:
  explicit FakeClientProxy(int &entered) : BaseClientProxy("client"), m_entered(entered)
  {
  }

  void *getEventTarget() const override
  {
    return const_cast<FakeClientProxy *>(this);
  }
  bool getClipboard(ClipboardID, IClipboard *) const override
  {
    return false;
  }
  void getShape(int32_t &x, int32_t &y, int32_t &width, int32_t &height) const override
  {
    x = 0;
    y = 0;
    width = 1000;
    height = 800;
  }
  void getCursorPos(int32_t &x, int32_t &y) const override
  {
    x = 500;
    y = 400;
  }
  void enter(int32_t, int32_t, uint32_t, KeyModifierMask, bool) override
  {
    ++m_entered;
  }
  bool leave() override
  {
    return true;
  }
  void setClipboard(ClipboardID, const IClipboard *) override
  {
  }
  void grabClipboard(ClipboardID) override
  {
  }
  void setClipboardDirty(ClipboardID, bool) override
  {
  }
  void keyDown(KeyID, KeyModifierMask, KeyButton, const std::string &) override
  {
  }
  void keyRepeat(KeyID, KeyModifierMask, int32_t, KeyButton, const std::string &) override
  {
  }
  void keyUp(KeyID, KeyModifierMask, KeyButton) override
  {
  }
  void mouseDown(ButtonID) override
  {
  }
  void mouseUp(ButtonID) override
  {
  }
  void mouseMove(int32_t, int32_t) override
  {
  }
  void mouseRelativeMove(int32_t, int32_t) override
  {
  }
  void mouseWheel(int32_t, int32_t) override
  {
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
  deskflow::IStream *getStream() const override
  {
    return nullptr;
  }

private:
  int &m_entered;
};

//! A server with a client on its right and a delay before switching to it
class DelayedSwitch
{
public:
  DelayedSwitch()
      : m_platform(new FakePlatformComputer(&m_events, true)),
        m_computer(m_platform, &m_events),
        m_primaryClient("server", &m_computer),
        m_config(&m_events),
        m_server(configure(m_config), &m_primaryClient, &m_computer, &m_events),
        m_client(new FakeClientProxy(m_entered))
  {
    m_server.adoptClient(m_client);
  }

  ~DelayedSwitch()
  {
    // before the server goes, which would say goodbye over the network
    disconnectClient();
  }

  void moveCursorToRightEdge()
  {
    auto *position = IPrimaryComputer::MotionInfo::alloc(999, 400);
    const Event event(EventTypes::PrimaryComputerMotionOnPrimary, m_primaryClient.getEventTarget(), position);
    m_events.dispatchEvent(event);
    Event::deleteData(event);
  }

  void disconnectClient()
  {
    // the server deletes the client, and stops listening to it
    m_events.dispatchEvent(Event(EventTypes::ClientProxyDisconnected, m_client));
  }

  bool isWaitingToSwitch() const
  {
    return m_events.hasTimer(&m_server);
  }

  void endDelay()
  {
    m_events.dispatchEvent(Event(EventTypes::Timer, &m_server));
  }

  int timesEntered() const
  {
    return m_entered;
  }

private:
  static deskflow::server::Config &configure(deskflow::server::Config &config)
  {
    config.addComputer("server");
    config.addComputer("client");
    config.connect("server", Direction::Right, 0.0f, 1.0f, "client", 0.0f, 1.0f);
    config.addOption("", kOptionComputerSwitchDelay, 250);
    return config;
  }

  int m_entered = 0;
  FakeEventQueue m_events;
  FakePlatformComputer *m_platform; // owned by m_computer
  deskflow::Computer m_computer;
  PrimaryClient m_primaryClient;
  deskflow::server::Config m_config;
  Server m_server;
  FakeClientProxy *m_client; // owned by m_server
};

} // namespace

void ServerTests::initTestCase()
{
  // keep away from the settings of an installed Orbit
  QVERIFY(m_settingsDir.isValid());
  qputenv("XDG_CONFIG_HOME", m_settingsDir.path().toUtf8());
  qputenv("XDG_STATE_HOME", m_settingsDir.path().toUtf8());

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

void ServerTests::switchDelay_clientStays_entersClient()
{
  DelayedSwitch setup;
  setup.moveCursorToRightEdge();
  QVERIFY(setup.isWaitingToSwitch());

  setup.endDelay();

  QCOMPARE(setup.timesEntered(), 1);
}

void ServerTests::switchDelay_clientDisconnects_staysOnServer()
{
  DelayedSwitch setup;
  setup.moveCursorToRightEdge();
  QVERIFY(setup.isWaitingToSwitch());

  setup.disconnectClient();

  // else the switch goes on with the deleted client
  QVERIFY(!setup.isWaitingToSwitch());
  QCOMPARE(setup.timesEntered(), 0);
}

QTEST_MAIN(ServerTests)
