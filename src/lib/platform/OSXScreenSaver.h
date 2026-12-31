/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2004 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include "deskflow/IScreenSaver.h"

#include <Carbon/Carbon.h>

#include <atomic>

class IEventQueue;

//! OSX screen saver implementation
class OSXScreenSaver : public IScreenSaver
{
public:
  OSXScreenSaver(IEventQueue *events, void *eventTarget);
  ~OSXScreenSaver();

  // IScreenSaver overrides
  void enable() override;
  void disable() override;
  void activate() override;
  void deactivate() override;
  bool isActive() const override;

private:
  void processLaunched(ProcessSerialNumber psn);
  void processTerminated(ProcessSerialNumber psn);

  static pascal OSStatus launchTerminationCallback(EventHandlerCallRef nextHandler, EventRef theEvent, void *userData);

private:
  // the target for the events we generate
  void *m_eventTarget;

  std::atomic<bool> m_enabled; //!< read by the callback, on the main thread
  void *m_screenSaverController;
  void *m_autoReleasePool;
  EventHandlerRef m_launchTerminationEventHandlerRef;
  ProcessSerialNumber m_screenSaverPSN = {0, 0};
  IEventQueue *m_events;
};
