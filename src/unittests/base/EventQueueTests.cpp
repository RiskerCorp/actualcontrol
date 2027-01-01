/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-10-26 by Lucas Magotteaux, 2026-12-30 by A. Ichou; see NOTICE.md.
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "arch/Arch.h"
#include "base/Log.h"

#include "base/EventQueue.h"

#include <array>
#include <cstdlib>
#include <memory>
#include <thread>
#include <vector>

namespace {

Arch s_arch;
Log s_log;    // loop() logs
int s_target; // of the events

} // namespace

SETUP()
{
  s_arch.init();
}

TEST(dispatchEvent_noHandler_returnsFalse)
{
  EventQueue events;

  CHECK(!events.dispatchEvent(Event(EventTypes::ClientDisconnected, &s_target)));
}

TEST(dispatchEvent_noTypeHandler_dispatchesUnknownHandler)
{
  EventQueue events;
  bool fallbackCalled = false;
  events.addHandler(EventTypes::Unknown, &s_target, [&fallbackCalled](const Event &) { fallbackCalled = true; });

  CHECK(events.dispatchEvent(Event(EventTypes::ClientDisconnected, &s_target)));
  CHECK(fallbackCalled);
}

TEST(dispatchEvent_handlerRemovesItself_keepsHandlerAliveUntilReturn)
{
  EventQueue events;
  auto handlerLifetime = std::make_shared<int>(1);
  std::weak_ptr<int> handlerLifetimeObserver = handlerLifetime;
  bool handlerAliveAfterRemoval = false;

  events.addHandler(
      EventTypes::ClientDisconnected, &s_target,
      [&events, &handlerLifetimeObserver, &handlerAliveAfterRemoval, handlerLifetime](const Event &) {
        events.removeHandler(EventTypes::ClientDisconnected, &s_target);
        handlerAliveAfterRemoval = handlerLifetime != nullptr && !handlerLifetimeObserver.expired();
      }
  );
  handlerLifetime.reset();

  CHECK(events.dispatchEvent(Event(EventTypes::ClientDisconnected, &s_target)));
  CHECK(handlerAliveAfterRemoval);
  CHECK(handlerLifetimeObserver.expired());
}

TEST(addEvent_byThreadsWhileLoopStarts_allArriveInOrder)
{
  constexpr int kRounds = 20;
  constexpr int kEvents = 500;
  for (int round = 0; round < kRounds; ++round) {
    EventQueue events;
    std::array<int, 4> received{}; // by thread, whose address is the target
    int misplaced = 0;
    size_t done = 0;
    for (auto &count : received) {
      events.addHandler(EventTypes::ClientDisconnected, &count, [&](const Event &event) {
        misplaced += *static_cast<const int *>(event.getData()) == count ? 0 : 1;
        if (++count == kEvents && ++done == received.size()) {
          events.addEvent(Event(EventTypes::Quit));
        }
      });
    }
    // or this test would never end when an event got lost
    auto *timeout = events.newOneShotTimer(5, nullptr);
    events.addHandler(EventTypes::Timer, timeout, [&events](const Event &) {
      events.addEvent(Event(EventTypes::Quit));
    });

    std::vector<std::thread> threads;
    for (auto &count : received) {
      threads.emplace_back([&events, target = &count] {
        for (int i = 0; i < kEvents; ++i) {
          auto *data = static_cast<int *>(malloc(sizeof(int)));
          *data = i;
          events.addEvent(Event(EventTypes::ClientDisconnected, target, data));
        }
      });
    }
    events.loop();
    for (auto &thread : threads) {
      thread.join();
    }
    events.deleteTimer(timeout);

    for (const int count : received) {
      CHECK_EQUAL(count, kEvents);
    }
    CHECK_EQUAL(misplaced, 0);
  }
}
