/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-10-26 by Lucas Magotteaux, 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "EventQueueTests.h"

#include "base/EventQueue.h"

#include <QTest>

#include <array>
#include <cstdlib>
#include <memory>
#include <thread>
#include <vector>

void EventQueueTests::initTestCase()
{
  m_arch.init();
}

void EventQueueTests::dispatchEvent_noHandler_returnsFalse()
{
  EventQueue events;

  QVERIFY(!events.dispatchEvent(Event(EventTypes::ClientDisconnected, this)));
}

void EventQueueTests::dispatchEvent_noTypeHandler_dispatchesUnknownHandler()
{
  EventQueue events;
  bool fallbackCalled = false;
  events.addHandler(EventTypes::Unknown, this, [&fallbackCalled](const Event &) { fallbackCalled = true; });

  QVERIFY(events.dispatchEvent(Event(EventTypes::ClientDisconnected, this)));
  QVERIFY(fallbackCalled);
}

void EventQueueTests::dispatchEvent_handlerRemovesItself_keepsHandlerAliveUntilReturn()
{
  EventQueue events;
  auto handlerLifetime = std::make_shared<int>(1);
  std::weak_ptr<int> handlerLifetimeObserver = handlerLifetime;
  bool handlerAliveAfterRemoval = false;

  events.addHandler(
      EventTypes::ClientDisconnected, this,
      [this, &events, &handlerLifetimeObserver, &handlerAliveAfterRemoval, handlerLifetime](const Event &) {
        events.removeHandler(EventTypes::ClientDisconnected, this);
        handlerAliveAfterRemoval = handlerLifetime != nullptr && !handlerLifetimeObserver.expired();
      }
  );
  handlerLifetime.reset();

  QVERIFY(events.dispatchEvent(Event(EventTypes::ClientDisconnected, this)));
  QVERIFY(handlerAliveAfterRemoval);
  QVERIFY(handlerLifetimeObserver.expired());
}

void EventQueueTests::addEvent_byThreadsWhileLoopStarts_allArriveInOrder()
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
      QCOMPARE(count, kEvents);
    }
    QCOMPARE(misplaced, 0);
  }
}

QTEST_MAIN(EventQueueTests)
