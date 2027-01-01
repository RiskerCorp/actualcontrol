/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2012 - 2026 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include "base/EventQueue.h"
#include "base/Log.h"
#include "common/ExitCodes.h"
#include "deskflow/IApp.h"
#include "net/SocketMultiplexer.h"

#include "deskflow/unix/AppUtilUnix.h"

#include <memory>
#include <stdexcept>
#include <string>

namespace deskflow {
class Computer;
}

class FileLogOutputter;
class IEventQueue;
class SocketMultiplexer;

class App : private IApp
{
public:
  explicit App(IEventQueue *events, const std::string &processName);
  App(App const &) = delete;
  App(App &&) = delete;
  ~App() override;

  App &operator=(App const &) = delete;
  App &operator=(App &&) = delete;

  virtual void parseArgs() = 0;
  virtual void loadConfig() = 0;
  virtual bool loadConfig(const std::string &filename) = 0;

  void setByeFunc(void (*bye)(int)) override
  {
    m_bye = bye;
  }
  void bye(int error) override
  {
    m_bye(error);
  }
  IEventQueue *getEvents() const override
  {
    return m_events;
  }

  ARCH_APP_UTIL &appUtil()
  {
    return m_appUtil;
  }

  //! Returns when the core has stopped
  void run();
  void quit() const;
  void setupFileLogging();
  void loggingFilterWarning() const;
  void initApp() override;

  void setEvents(EventQueue &events)
  {
    m_events = &events;
  }
  void setSocketMultiplexer(std::unique_ptr<SocketMultiplexer> &&sm)
  {
    m_socketMultiplexer = std::move(sm);
  }

  SocketMultiplexer *getSocketMultiplexer() const
  {
    return m_socketMultiplexer.get();
  }

  static App &instance()
  {
    assert(s_instance != nullptr);
    return *s_instance;
  }

  const std::string &processName() const
  {
    return m_pname;
  }

  void handleComputerError() const;

  void updateExitCode(int errorCode)
  {
    m_exitCode = errorCode;
  }

  int getExitCode() const
  {
    return m_exitCode;
  }

private:
  void (*m_bye)(int);
  IEventQueue *m_events = nullptr;
  static App *s_instance;
  FileLogOutputter *m_fileLog = nullptr;
  ARCH_APP_UTIL m_appUtil;
  std::unique_ptr<SocketMultiplexer> m_socketMultiplexer;
  std::string m_pname;
  int m_exitCode = s_exitSuccess;
};
