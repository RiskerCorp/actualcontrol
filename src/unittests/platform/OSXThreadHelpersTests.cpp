/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "platform/OSXCallbackTargets.h"
#include "platform/OSXRunLoop.h"

#include <QTest>

#include <atomic>
#include <semaphore>
#include <thread>

class OSXThreadHelpersTests : public QObject
{
  Q_OBJECT

private Q_SLOTS:
  void stopRunLoop_beforeItRuns_stopsItAnyway()
  {
    std::atomic<CFRunLoopRef> runLoop = nullptr;
    std::binary_semaphore stopped(0);
    std::atomic<bool> ended = false;
    std::thread thread([&] {
      runLoop = CFRunLoopGetCurrent();
      // without a source or timer a run loop ends by itself
      auto *timer =
          CFRunLoopTimerCreateWithHandler(nullptr, CFAbsoluteTimeGetCurrent() + 5, 0, 0, 0, ^(CFRunLoopTimerRef) {
            CFRunLoopStop(CFRunLoopGetCurrent());
          });
      CFRunLoopAddTimer(runLoop, timer, kCFRunLoopDefaultMode);
      stopped.acquire();
      const auto start = CFAbsoluteTimeGetCurrent();
      CFRunLoopRun();
      ended = CFAbsoluteTimeGetCurrent() - start < 3;
      CFRelease(timer);
    });
    while (runLoop == nullptr) {
      std::this_thread::yield();
    }

    stopRunLoop(runLoop);
    stopped.release();
    thread.join();

    QVERIFY(ended);
  }

  void remove_duringCallback_waitsForIt()
  {
    OSXCallbackTargets<int> targets;
    int target = 0;
    targets.add(&target);
    std::binary_semaphore started(0);
    std::thread callback([&] {
      targets.with(&target, [&started](int &value) {
        started.release();
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        value = 1;
      });
    });
    started.acquire();

    targets.remove(&target);
    const int atRemoval = target;
    targets.with(&target, [](int &value) { value = 2; });
    callback.join();

    QCOMPARE(atRemoval, 1); // the callback was done
    QCOMPARE(target, 1);    // and none came after
  }
};

QTEST_GUILESS_MAIN(OSXThreadHelpersTests)
#include "OSXThreadHelpersTests.moc"
