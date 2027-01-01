/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "CoreIpc.h"

#include "CoreIpcServer.h"

#include <dispatch/dispatch.h>

void ipcSendToClient(const std::string &command, const std::string &args)
{
  // a copy: the block runs when the arguments are gone
  const auto message = args.empty() ? command : command + "=" + args;
  // callers may not be on the main thread, and the server only works there
  dispatch_async(dispatch_get_main_queue(), ^{
    deskflow::core::ipc::CoreIpcServer::instance().broadcast(message);
  });
}

void ipcSendConnectionState(deskflow::core::ConnectionState state)
{
  const auto name = [state] {
    switch (state) {
      using enum deskflow::core::ConnectionState;
    case Disconnected:
      return "Disconnected";
    case Connecting:
      return "Connecting";
    case Connected:
      return "Connected";
    case Listening:
      return "Listening";
    }
  };
  ipcSendToClient("connectionState", name());
}
