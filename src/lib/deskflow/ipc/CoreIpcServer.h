/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025-2026 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include <dispatch/dispatch.h>

#include <atomic>
#include <deque>
#include <functional>
#include <map>
#include <string>

namespace deskflow::core::ipc {

//! Where the gui connects to the core: a socket in the folder for temporary files
/*!
Both sides send lines of text, "command" or "command=arguments". A client
starts with "hello=<version>". Works on the main thread, while its loop runs.
*/
class CoreIpcServer
{
public:
  static CoreIpcServer &instance();

  //! Called when the gui asks for it
  std::function<void()> onStop;
  std::function<void()> onReload;

  void listen();
  //! Ends the connections, and listening
  void close();
  //! To every client; kept for the first one if there is none
  void broadcast(const std::string &message);
  //! True if a client (the gui) is connected; any thread
  bool hasClient() const
  {
    return m_clientCount > 0;
  }

private:
  struct Client
  {
    dispatch_source_t input;
    std::string received; //!< Of a line that is not complete yet
  };

  CoreIpcServer() = default;

  void accept();
  void read(int socket);
  void handle(int socket, const std::string &message);
  void hello(int socket, const std::string &version);
  void send(int socket, const std::string &message);
  void disconnect(int socket);

  dispatch_source_t m_listener = nullptr;
  std::map<int, Client> m_clients; //!< By their socket
  std::atomic<size_t> m_clientCount = 0;
  std::deque<std::string> m_pending;
};

//! Files of programs that run go in this folder
std::string temporaryFolder();

} // namespace deskflow::core::ipc
