/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2027 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "FakeEventQueue.h"
#include "FakePlatformComputer.h"

#include "arch/Arch.h"
#include "base/Log.h"
#include "common/Settings.h"
#include "deskflow/Computer.h"
#include "deskflow/ServerApp.h"

#include <arpa/inet.h>
#include <filesystem>
#include <fstream>
#include <functional>
#include <netinet/in.h>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

namespace {

Arch s_arch;
Log s_log;

sockaddr_in localAddress(int port)
{
  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_port = htons(port);
  address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  return address;
}

//! Another program that listens on a port
class OtherProgram
{
public:
  explicit OtherProgram(int port = 0) : m_socket(::socket(AF_INET, SOCK_STREAM, 0))
  {
    // as the server does, for a port that was in use a moment ago
    const int on = 1;
    ::setsockopt(m_socket, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));
    auto address = localAddress(port);
    if (::bind(m_socket, reinterpret_cast<const sockaddr *>(&address), sizeof(address)) != 0 ||
        ::listen(m_socket, 1) != 0) {
      throw std::runtime_error("the other program can't have the port");
    }
    socklen_t size = sizeof(address);
    ::getsockname(m_socket, reinterpret_cast<sockaddr *>(&address), &size);
    m_port = ntohs(address.sin_port);
  }

  ~OtherProgram()
  {
    ::close(m_socket);
  }

  OtherProgram(const OtherProgram &) = delete;
  OtherProgram &operator=(const OtherProgram &) = delete;

  int m_port = 0;

private:
  int m_socket;
};

//! The server of this Mac, with a screen that isn't there
class TestServerApp : public ServerApp
{
public:
  explicit TestServerApp(FakeEventQueue &events) : ServerApp(&events), m_events(events)
  {
  }

  deskflow::Computer *createComputer() override
  {
    m_computer = new FakePlatformComputer(&m_events, true);
    return new deskflow::Computer(m_computer, &m_events);
  }

  //! Runs \p test while the server does
  static void run(const std::function<void(TestServerApp &)> &test)
  {
    const int port = OtherProgram().m_port;
    Settings::setValue(Settings::Core::Interface, std::string("127.0.0.1"));
    Settings::setValue(Settings::Core::Port, port);
    Settings::setValue(Settings::Core::ComputerName, std::string("server"));
    std::filesystem::create_directories(std::filesystem::path(Settings::serverConfigFile()).parent_path());
    std::ofstream(Settings::serverConfigFile()) << "";

    FakeEventQueue events;
    TestServerApp app(events);
    app.m_port = port;
    events.m_onLoop = [&] {
      events.m_onLoop = nullptr;
      test(app);
    };
    app.runInner([] { return ServerApp::instance().start(); });
  }

  //! Whether a client can connect
  bool isListening() const
  {
    const int socket = ::socket(AF_INET, SOCK_STREAM, 0);
    const auto address = localAddress(m_port);
    const bool isConnected = ::connect(socket, reinterpret_cast<const sockaddr *>(&address), sizeof(address)) == 0;
    ::close(socket);
    return isConnected;
  }

  void dispatch(EventTypes type)
  {
    m_events.dispatchEvent(Event(type, m_computer->getEventTarget()));
  }

  FakeEventQueue &m_events;
  int m_port = 0;

private:
  FakePlatformComputer *m_computer = nullptr;
};

} // namespace

TEST(resume_portNotFreeYet_listensOnceItIs)
{
  TestServerApp::run([](TestServerApp &app) {
    CHECK(app.isListening());
    app.dispatch(EventTypes::ComputerSuspend);
    CHECK(!app.isListening());
    {
      const OtherProgram other(app.m_port);
      app.dispatch(EventTypes::ComputerResume);
      app.m_events.fireTimers();
      app.m_events.fireTimers();
    }
    CHECK(!app.isListening());
    app.m_events.fireTimers();
    CHECK(app.isListening());
  });
}

TEST(resume_whileClientsStillLeave_listensAgain)
{
  TestServerApp::run([](TestServerApp &app) {
    app.m_events.m_onLoop = [&app] { app.dispatch(EventTypes::ComputerResume); };
    app.dispatch(EventTypes::ComputerSuspend);
    app.m_events.m_onLoop = nullptr;
    CHECK(app.isListening());
  });
}

TEST(suspend_whileRetrying_staysAway)
{
  TestServerApp::run([](TestServerApp &app) {
    app.dispatch(EventTypes::ComputerSuspend);
    {
      const OtherProgram other(app.m_port);
      app.dispatch(EventTypes::ComputerResume);
      app.dispatch(EventTypes::ComputerSuspend);
    }
    app.m_events.fireTimers();
    CHECK(!app.isListening());
    app.dispatch(EventTypes::ComputerResume);
    CHECK(app.isListening());
  });
}
