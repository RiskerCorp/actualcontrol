/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025-2026 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "CoreIpcServer.h"

#include "base/Log.h"
#include "common/Constants.h"
#include "common/VersionInfo.h"
#include "deskflow/ScreenUnlock.h"

#include <cerrno>
#include <cstdlib>
#include <cstring>

#include <fcntl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

namespace deskflow::core::ipc {

namespace {

constexpr size_t kMaxLineSize = 64 * 1024;
//! Of a core without a gui, which goes on for days
constexpr size_t kMaxPending = 1000;

std::string socketPath()
{
  return temporaryFolder() + "/" + kCoreIpcName;
}

//! Calls @p handler on the main thread when there is something to read
dispatch_source_t watch(int socket, dispatch_block_t handler)
{
  auto *source = dispatch_source_create(DISPATCH_SOURCE_TYPE_READ, socket, 0, dispatch_get_main_queue());
  dispatch_source_set_event_handler(source, handler);
  // not earlier: the system may still use it for this source
  dispatch_source_set_cancel_handler(source, ^{
    ::close(socket);
  });
  dispatch_resume(source);
  return source;
}

void stopWatching(dispatch_source_t source)
{
  dispatch_source_cancel(source);
  dispatch_release(source);
}

} // namespace

std::string temporaryFolder()
{
  const auto *set = std::getenv("TMPDIR");
  std::string folder = set != nullptr && *set != '\0' ? set : "/tmp";
  while (folder.size() > 1 && folder.ends_with('/'))
    folder.pop_back();
  return folder;
}

CoreIpcServer &CoreIpcServer::instance()
{
  // never destroyed: threads may still send something while the core exits
  static auto *server = new CoreIpcServer; // NOSONAR
  return *server;
}

void CoreIpcServer::listen()
{
  const auto path = socketPath();
  sockaddr_un address{};
  address.sun_family = AF_UNIX;
  if (path.size() >= sizeof(address.sun_path)) {
    LOG_ERR("ipc server cannot listen, path too long: %s", path.c_str());
    return;
  }
  std::strcpy(address.sun_path, path.c_str());

  const int socket = ::socket(AF_UNIX, SOCK_STREAM, 0);
  fcntl(socket, F_SETFD, FD_CLOEXEC);
  fcntl(socket, F_SETFL, O_NONBLOCK);
  ::unlink(path.c_str()); // of a core that was killed
  // only for this user
  if (::bind(socket, reinterpret_cast<const sockaddr *>(&address), sizeof(address)) != 0 ||
      ::chmod(path.c_str(), S_IRUSR | S_IWUSR) != 0 || ::listen(socket, 8) != 0) {
    LOG_ERR("ipc server failed to listen on %s: %s", path.c_str(), std::strerror(errno));
    ::close(socket);
    return;
  }
  m_listener = watch(socket, ^{
    accept();
  });
  LOG_DEBUG("ipc server listening on: %s", path.c_str());
}

void CoreIpcServer::close()
{
  while (!m_clients.empty())
    disconnect(m_clients.begin()->first);
  if (m_listener != nullptr) {
    stopWatching(m_listener);
    m_listener = nullptr;
    ::unlink(socketPath().c_str());
  }
}

void CoreIpcServer::broadcast(const std::string &message)
{
  if (m_clients.empty()) {
    LOG_VERBOSE("ipc server has no clients, message queued: %s", message.c_str());
    m_pending.push_back(message);
    if (m_pending.size() > kMaxPending)
      m_pending.pop_front();
    return;
  }
  // sending may end the connection
  for (const auto &[socket, _] : std::map(m_clients))
    send(socket, message);
}

void CoreIpcServer::accept()
{
  const int socket = ::accept(static_cast<int>(dispatch_source_get_handle(m_listener)), nullptr, nullptr);
  if (socket < 0) {
    LOG_ERR("ipc server failed to get new connection: %s", std::strerror(errno));
    return;
  }
  LOG_DEBUG("ipc server got new connection");
  const int on = 1;
  const timeval second{1, 0};
  fcntl(socket, F_SETFD, FD_CLOEXEC);
  fcntl(socket, F_SETFL, 0);
  setsockopt(socket, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof(on));
  // a gui that hangs must not stop the core
  setsockopt(socket, SOL_SOCKET, SO_SNDTIMEO, &second, sizeof(second));
  m_clients[socket] = {
      watch(
          socket,
          ^{
            read(socket);
          }
      ),
      {}
  };
  m_clientCount = m_clients.size();
}

void CoreIpcServer::disconnect(int socket)
{
  const auto client = m_clients.find(socket);
  if (client == m_clients.end())
    return;
  LOG_DEBUG("ipc server client disconnected");
  ::shutdown(socket, SHUT_RDWR);
  stopWatching(client->second.input);
  m_clients.erase(client);
  m_clientCount = m_clients.size();
}

void CoreIpcServer::read(int socket)
{
  if (!m_clients.contains(socket))
    return;
  char data[4096];
  const auto size = ::read(socket, data, sizeof(data));
  if (size <= 0) {
    disconnect(socket);
    return;
  }
  m_clients[socket].received.append(data, size);

  // handling a line may end the connection
  while (m_clients.contains(socket)) {
    auto &received = m_clients[socket].received;
    const auto end = received.find('\n');
    if (end == std::string::npos) {
      if (received.size() > kMaxLineSize)
        disconnect(socket);
      return;
    }
    const auto line = received.substr(0, end);
    received.erase(0, end + 1);
    handle(socket, line);
  }
}

void CoreIpcServer::send(int socket, const std::string &message)
{
  const auto line = message + '\n';
  for (size_t sent = 0; sent < line.size();) {
    const auto size = ::write(socket, line.data() + sent, line.size() - sent);
    if (size < 0 && errno == EINTR)
      continue;
    if (size <= 0) {
      LOG_ERR("ipc server failed to write to client: %s", std::strerror(errno));
      disconnect(socket);
      return;
    }
    sent += size;
  }
  LOG_VERBOSE("ipc server wrote message to client: %s", message.c_str());
}

void CoreIpcServer::handle(int socket, const std::string &message)
{
  const auto equals = message.find('=');
  const auto command = message.substr(0, equals);
  const auto arguments = equals == std::string::npos ? "" : message.substr(equals + 1);
  LOG_VERBOSE("ipc server got message: %s", command.c_str());

  if (command == "hello") {
    hello(socket, arguments);
  } else if (command == "noop") {
    send(socket, "ok");
  } else if (command == "touchIdResult") {
    // "<nonce>:<0|1|u>", from the gui showing Touch ID in its menu bar icon
    using screenunlock::menubar::Answer;
    if (const auto colon = arguments.find(':'); colon != std::string::npos) {
      const auto answer = arguments.substr(colon + 1);
      screenunlock::menubar::deliver(
          arguments.substr(0, colon), answer == "1"   ? Answer::Succeeded
                                      : answer == "u" ? Answer::NotShown
                                                      : Answer::Failed
      );
    }
  } else if (command == "stop") {
    send(socket, "ok");
    broadcast("bye");
    if (onStop)
      onStop();
  } else if (command == "reload") {
    // the configuration and options again, without dropping the connected clients
    send(socket, "ok");
    if (onReload)
      onReload();
  } else {
    LOG_WARN("ipc server got unknown command: %s", command.c_str());
  }
}

void CoreIpcServer::hello(int socket, const std::string &version)
{
  const auto ownVersion = std::string(kVersion) + "+" + kVersionGitSha;
  if (version.empty()) {
    LOG_ERR("ipc client hello missing version");
    send(socket, "error=missing version");
    disconnect(socket);
    return;
  }
  if (version != ownVersion) {
    LOG_WARN("ipc client version mismatch (client: %s, server: %s)", version.c_str(), ownVersion.c_str());
    send(socket, "versionMismatch=" + ownVersion);
    return;
  }
  send(socket, "hello=" + ownVersion);
  for (const auto &message : std::exchange(m_pending, {}))
    send(socket, message);
}

} // namespace deskflow::core::ipc
