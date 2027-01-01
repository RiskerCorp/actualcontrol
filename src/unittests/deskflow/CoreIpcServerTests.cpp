/*
 * Actual Control -- keyboard, mouse and trackpad sharing between Macs
 * SPDX-FileCopyrightText: (C) 2027 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "arch/Arch.h"
#include "common/Constants.h"
#include "common/VersionInfo.h"
#include "deskflow/FileDrag.h"
#include "deskflow/ScreenUnlock.h"
#include "deskflow/ipc/CoreIpc.h"
#include "deskflow/ipc/CoreIpcServer.h"

#include <cstdlib>
#include <memory>

#include <fcntl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

using deskflow::core::ipc::CoreIpcServer;

namespace {

// the socket of a core in use here stays as it is
const test::TempFolder s_folder;

const std::string s_version = std::string(kVersion) + "+" + kVersionGitSha;

//! The gui's end of the connection
class Gui
{
public:
  Gui() : m_socket(::socket(AF_UNIX, SOCK_STREAM, 0))
  {
    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    strlcpy(address.sun_path, (s_folder / kCoreIpcName).c_str(), sizeof(address.sun_path));
    isOpen = ::connect(m_socket, reinterpret_cast<sockaddr *>(&address), sizeof(address)) == 0;
    fcntl(m_socket, F_SETFL, O_NONBLOCK);
    const int on = 1;
    setsockopt(m_socket, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof(on)); // for when the other end is closed
  }
  ~Gui()
  {
    ::close(m_socket);
  }
  Gui(const Gui &) = delete;
  Gui &operator=(const Gui &) = delete;

  void send(const std::string &text) const
  {
    ::write(m_socket, text.data(), text.size());
  }

  //! Whether it got just @p text since the last time
  bool gets(const std::string &text)
  {
    const bool isGood = test::waitFor([&] {
      read();
      return m_received.size() >= text.size();
    });
    return std::exchange(m_received, {}) == text && isGood;
  }

  bool isClosed()
  {
    return test::waitFor([&] { return hasEnded(); });
  }

  bool hasEnded()
  {
    read();
    return !isOpen;
  }

  bool isOpen = false;

private:
  void read()
  {
    char data[4096];
    ssize_t size = 0;
    while ((size = ::read(m_socket, data, sizeof(data))) > 0)
      m_received.append(data, size);
    if (size == 0)
      isOpen = false;
  }

  int m_socket;
  std::string m_received;
};

} // namespace

SETUP()
{
  static Arch arch;
  arch.init();
  setenv("TMPDIR", s_folder.path().c_str(), 1);
  // a core that was killed leaves its socket behind
  test::writeFile(s_folder / kCoreIpcName, "");
  CoreIpcServer::instance().listen();
}

TEST(guiThatIsGoneAtOnce_doesNotStopTheCore)
{
  for (int i = 0; i < 20; ++i) {
    CHECK(Gui().isOpen);
    test::wait(std::chrono::milliseconds(i % 3));
    ipcSendToClient("noop");
  }
  CHECK_SOON(!CoreIpcServer::instance().hasClient());
  // what nobody got goes to the next one, which is not for the other tests
  Gui gui;
  gui.send("hello=" + s_version + "\n");
  CHECK_SOON(!gui.gets(""));
}

TEST(hello_getsWhatWasSaidBefore)
{
  CHECK_SOON(!CoreIpcServer::instance().hasClient());
  ipcSendToClient("connectionError", "timeout");
  ipcSendConnectionState(deskflow::core::ConnectionState::Connecting);

  Gui gui;
  gui.send("hello=" + s_version + "\n");
  CHECK(gui.gets("hello=" + s_version + "\nconnectionError=timeout\nconnectionState=Connecting\n"));
  CHECK(CoreIpcServer::instance().hasClient());

  ipcSendToClient("unlockDone");
  CHECK(gui.gets("unlockDone\n"));
}

TEST(hello_ofAnotherVersion)
{
  Gui gui;
  gui.send("hello=1.0+abc\n");
  CHECK(gui.gets("versionMismatch=" + s_version + "\n"));
  gui.send("hello\n");
  CHECK(gui.gets("error=missing version\n"));
  CHECK(gui.isClosed());
}

TEST(lines_inPiecesAndTogether)
{
  Gui gui;
  gui.send("no");
  test::wait(std::chrono::milliseconds(20));
  gui.send("op\nnoop\nunknown\nnoo");
  CHECK(gui.gets("ok\nok\n"));
  gui.send("p\n");
  CHECK(gui.gets("ok\n"));
}

TEST(lineWithoutEnd_isCutOff)
{
  Gui gui;
  const std::string part(4000, 'x');
  CHECK(test::waitFor([&] {
    gui.send(part);
    return gui.hasEnded();
  }));
}

TEST(reloadAndStop_reachTheCore)
{
  int reloads = 0;
  int stops = 0;
  CoreIpcServer::instance().onReload = [&reloads] { ++reloads; };
  CoreIpcServer::instance().onStop = [&stops] { ++stops; };

  Gui gui;
  Gui other;
  gui.send("reload\n");
  CHECK(gui.gets("ok\n"));
  CHECK_EQUAL(reloads, 1);

  gui.send("stop\n");
  CHECK(gui.gets("ok\nbye\n"));
  CHECK(other.gets("bye\n"));
  CHECK_EQUAL(stops, 1);
}

TEST(copiesAtOnce_areToldOnce)
{
  using deskflow::filedrag::CopyInProgress;
  Gui gui;
  gui.send("noop\n"); // from here on it gets everything
  CHECK(gui.gets("ok\n"));
  auto first = std::make_unique<CopyInProgress>();
  auto second = std::make_unique<CopyInProgress>();
  CHECK(gui.gets("copyingFiles=1\n"));
  first.reset();
  ipcSendToClient("noop");
  CHECK(gui.gets("noop\n"));
  second.reset();
  CHECK(gui.gets("copyingFiles=0\n"));
}

TEST(close_endsEverything)
{
  Gui gui;
  CHECK_SOON(CoreIpcServer::instance().hasClient());

  CoreIpcServer::instance().close();

  CHECK(gui.isClosed());
  CHECK(!CoreIpcServer::instance().hasClient());
  CHECK(!std::filesystem::exists(s_folder / kCoreIpcName));
}
