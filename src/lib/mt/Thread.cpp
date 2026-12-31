/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#include "mt/Thread.h"

#include "arch/Arch.h"
#include "arch/ArchException.h"
#include "base/IJob.h"
#include "base/Log.h"
#include "mt/MTException.h"
#include <exception>

//
// Thread
//

Thread::Thread(IJob *job)
{
  m_thread = ARCH->newThread(&Thread::threadFunc, job);
  if (m_thread == nullptr) {
    // couldn't create thread
    delete job;
    throw MTThreadUnavailableException();
  }
}

Thread::Thread(const Thread &thread) : m_thread{ARCH->copyThread(thread.m_thread)}
{
  // do nothing
}

Thread::Thread(ArchThread adoptedThread) : m_thread{adoptedThread}
{
  // do nothing
}

Thread::~Thread()
{
  ARCH->closeThread(m_thread);
}

Thread &Thread::operator=(const Thread &thread)
{
  // copy given thread and release ours
  ArchThread copy = ARCH->copyThread(thread.m_thread);
  ARCH->closeThread(m_thread);

  // cut over
  m_thread = copy;

  return *this;
}

void Thread::cancel()
{
  ARCH->cancelThread(m_thread);
}

void Thread::unblockPollSocket()
{
  ARCH->unblockPollSocket(m_thread);
}

Thread Thread::getCurrentThread()
{
  return Thread(ARCH->newCurrentThread());
}

void Thread::testCancel()
{
  ARCH->testCancelThread();
}

bool Thread::wait(double timeout) const
{
  return ARCH->wait(m_thread, timeout);
}

bool Thread::operator==(const Thread &thread) const
{
  return ARCH->isSameThread(m_thread, thread.m_thread);
}

void *Thread::threadFunc(void *vjob)
{
  // get this thread's id for logging
  IArchMultithread::ThreadID id;
  {
    ArchThread thread = ARCH->newCurrentThread();
    id = ARCH->getIDOfThread(thread);
    ARCH->closeThread(thread);
  }

  // get job
  auto *job = static_cast<IJob *>(vjob);

  // run job
  try {
    // go
    LOG_VERBOSE("thread 0x%08x entry", id);
    job->run();
    LOG_VERBOSE("thread 0x%08x exit", id);
  } catch (ThreadCancelException &) {
    // client called cancel()
    LOG_VERBOSE("caught cancel on thread 0x%08x", id);
    delete job;
    throw;
  } catch (BaseException &e) {
    LOG_ERR("exception on thread 0x%08x: %s", id, e.what());
    delete job;
    throw;
  } catch (std::exception &e) {
    LOG_ERR("standard exception on thread 0x%08x: %s", id, e.what());
    delete job;
    throw;
  } catch (...) {
    LOG_ERR("non-exception throw on thread 0x%08x: <unknown>", id);
    delete job;
    throw;
  }

  // done with job
  delete job;

  return nullptr;
}
