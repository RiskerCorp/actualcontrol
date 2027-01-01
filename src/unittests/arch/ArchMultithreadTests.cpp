/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "arch/Arch.h"
#include "arch/ArchException.h"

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

Arch s_arch;

} // namespace

SETUP()
{
  s_arch.init();
}

// macOS gives a new thread the pthread_t of one that ended. It was then taken
// for the old one, and could not be cancelled.
TEST(cancelThread_afterForeignThreadEnded_cancelsTheNewThread)
{
  for (int i = 0; i < 20; ++i) {
    std::thread([] { ARCH->testCancelThread(); }).join();

    std::atomic<bool> running = false;
    auto *thread = ARCH->newThread(runUntilCancelled, &running);
    CHECK_SOON(running);
    ARCH->cancelThread(thread);

    CHECK(ARCH->wait(thread, 3.0));
    ARCH->closeThread(thread);
  }
}

// Last: the main thread can be cancelled only once.
TEST(raiseSignal_withoutHandler_cancelsTheMainThread)
{
  std::atomic<bool> raised = false;
  std::thread signals([&raised] {
    ARCH->raiseSignal(Arch::ThreadSignal::Terminate);
    raised = true;
  });
  signals.detach(); // it never ended when this went wrong
  CHECK_SOON(raised);

  CHECK_THROWS(ThreadCancelException, ARCH->testCancelThread());
}
