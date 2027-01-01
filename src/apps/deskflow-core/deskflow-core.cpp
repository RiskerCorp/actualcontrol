/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Chris Rizzitello <sithlord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2012 - 2016, 2025 - 2026 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "CoreArguments.h"

#include "arch/Arch.h"
#include "base/EventQueue.h"
#include "base/Log.h"
#include "common/Constants.h"
#include "common/ExitCodes.h"
#include "common/Settings.h"
#include "deskflow/ClientApp.h"
#include "deskflow/ServerApp.h"
#include "deskflow/ipc/CoreIpcServer.h"
#include "platform/OSXMainLoop.h"
#include "platform/OSXQuitHandler.h"

#include <filesystem>
#include <thread>

#include <fcntl.h>
#include <sys/file.h>

using deskflow::core::ipc::CoreIpcServer;

namespace {

//! False if another core of this user has it; it is free again when that one ends
bool takeTurn()
{
  const auto path = deskflow::core::ipc::temporaryFolder() + "/" + kCoreBinName + ".lock";
  const int file = open(path.c_str(), O_CREAT | O_RDWR | O_CLOEXEC, S_IRUSR | S_IWUSR);
  // without the file nothing is known, which is no reason to do nothing
  return file < 0 || flock(file, LOCK_EX | LOCK_NB) == 0;
}

App *createApp(CoreArguments::Mode mode, EventQueue &events, const std::string &processName)
{
  if (mode == CoreArguments::Mode::Server)
    return new ServerApp(&events, processName);
  return new ClientApp(&events, processName);
}

} // namespace

int main(int argc, char **argv)
{
  const auto arguments = CoreArguments::parse(argc, argv);

  // These are never destroyed: threads that nobody waits for (a slow file scan,
  // a Touch ID prompt, the drag helper) may still use them while we exit.
  auto *arch = new Arch; // NOSONAR
  arch->init();
  new Log; // NOSONAR

  if (!takeTurn() && !arguments.newInstance) {
    LOG_WARN("an instance of %s core is already running", kAppName);
    return s_exitDuplicate;
  }
  if (!arguments.settingsFile.empty())
    Settings::setSettingsFile(arguments.settingsFile);

  auto &events = *new EventQueue; // NOSONAR
  auto *app = createApp(arguments.mode, events, std::filesystem::path(argv[0]).filename());
  installCocoaQuitHandler([](void *context) { static_cast<App *>(context)->quit(); }, app);

  auto &server = CoreIpcServer::instance();
  server.onStop = [app] { app->quit(); };
  // like SIGHUP: the app takes its configuration again on its own thread
  server.onReload = [&events] { events.addEvent(Event(EventTypes::ServerAppReloadConfig, events.getSystemTarget())); };
  server.listen();

  std::thread thread;
  runMainLoop([&thread, app] {
    thread = std::thread([app] {
      app->run();
      stopMainLoop();
    });
  });
  thread.join();
  server.close();

  const int exitCode = app->getExitCode();
  delete app;

  LOG_DEBUG("core exited, code: %d", exitCode);
  return exitCode;
}
