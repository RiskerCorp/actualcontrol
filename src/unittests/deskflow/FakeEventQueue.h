/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include "base/Event.h"
#include "base/EventQueueTimer.h"
#include "base/EventTypes.h"
#include "base/IEventQueue.h"

#include <iterator>
#include <map>
#include <utility>

//! Event queue that only runs what a test tells it to
/*!
Events are handled right away when a test dispatches them. Events the code
under test adds are dropped, and timers never fire on their own: a test
calls fireTimers().
*/
class FakeEventQueue : public IEventQueue
{
public:
  ~FakeEventQueue() override
  {
    for (const auto &[timer, target] : m_timers) {
      delete timer;
    }
  }

  //! True if a timer for \p target is running.
  bool hasTimer(const void *target) const
  {
    for (const auto &[timer, timerTarget] : m_timers) {
      if (timerTarget == target) {
        return true;
      }
    }
    return false;
  }

  //! Fire every running timer once.
  void fireTimers()
  {
    const auto due = m_timers;
    for (const auto &[timer, target] : due) {
      // an earlier handler may have deleted this one
      if (m_timers.contains(timer)) {
        dispatchEvent(Event(EventTypes::Timer, target));
      }
    }
  }

  // IEventQueue overrides
  int loop() override
  {
    return 0;
  }

  void adoptBuffer(IEventQueueBuffer *) override
  {
  }

  bool getEvent(Event &, double = -1.0) override
  {
    return false;
  }

  bool dispatchEvent(const Event &event) override
  {
    // as the real queue: the handler for the type, else the catch-all one
    auto handler = m_handlers.find({event.getTarget(), event.getType()});
    if (handler == m_handlers.end()) {
      handler = m_handlers.find({event.getTarget(), EventTypes::Unknown});
    }
    if (handler == m_handlers.end()) {
      return false;
    }
    // the handler may remove itself
    const auto callback = handler->second;
    callback(event);
    return true;
  }

  void addEvent(Event &&event) override
  {
    Event::deleteData(event);
  }

  EventQueueTimer *newTimer(double, void *target) override
  {
    auto *timer = new EventQueueTimer;
    m_timers[timer] = target != nullptr ? target : timer;
    return timer;
  }

  EventQueueTimer *newOneShotTimer(double duration, void *target) override
  {
    return newTimer(duration, target);
  }

  void deleteTimer(EventQueueTimer *timer) override
  {
    if (m_timers.erase(timer) != 0) {
      delete timer;
    }
  }

  void addHandler(EventTypes type, void *target, const EventHandler &handler) override
  {
    m_handlers[{target, type}] = handler;
  }

  void removeHandler(EventTypes type, void *target) override
  {
    m_handlers.erase({target, type});
  }

  void removeHandlers(void *target) override
  {
    for (auto it = m_handlers.begin(); it != m_handlers.end();) {
      it = it->first.first == target ? m_handlers.erase(it) : std::next(it);
    }
  }

  void waitForReady() const override
  {
  }

  void *getSystemTarget() override
  {
    return this;
  }

private:
  std::map<std::pair<void *, EventTypes>, EventHandler> m_handlers;
  std::map<EventQueueTimer *, void *> m_timers;
};
