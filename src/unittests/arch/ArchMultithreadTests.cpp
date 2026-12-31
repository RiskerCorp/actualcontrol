/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "arch/Arch.h"
#include "arch/ArchException.h"

#include <QTest>

#include <atomic>
#include <thread>

namespace {

//! Runs until it is cancelled
void *runUntilCancelled(void *running)
{
  *static_cast<std::atomic<bool> *>(running) = true;
  while (true) {
    Arch::sleep(0.01); // a cancellation point
  }
}

} // namespace

class ArchMultithreadTests : public QObject
{
  Q_OBJECT

private Q_SLOTS:
  void initTestCase()
  {
    m_arch.init();
  }

  // macOS gives a new thread the pthread_t of one that ended. It was then taken
  // for the old one, and could not be cancelled.
  void cancelThread_afterForeignThreadEnded_cancelsTheNewThread()
  {
    for (int i = 0; i < 20; ++i) {
      std::thread([] { ARCH->testCancelThread(); }).join();

      std::atomic<bool> running = false;
      auto *thread = ARCH->newThread(runUntilCancelled, &running);
      QTRY_VERIFY(running);
      ARCH->cancelThread(thread);

      QVERIFY(ARCH->wait(thread, 3.0));
      ARCH->closeThread(thread);
    }
  }

  // Last: the main thread can be cancelled only once.
  void raiseSignal_withoutHandler_cancelsTheMainThread()
  {
    std::atomic<bool> raised = false;
    std::thread signals([&raised] {
      ARCH->raiseSignal(Arch::ThreadSignal::Terminate);
      raised = true;
    });
    signals.detach(); // it never ended when this went wrong
    QTRY_VERIFY_WITH_TIMEOUT(raised, 3000);

    QVERIFY_THROWS_EXCEPTION(ThreadCancelException, ARCH->testCancelThread());
  }

private:
  Arch m_arch;
};

QTEST_GUILESS_MAIN(ArchMultithreadTests)
#include "ArchMultithreadTests.moc"
