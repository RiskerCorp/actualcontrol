/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "arch/unix/ArchMultithreadPosix.h"

#include "arch/Arch.h"
#include "arch/ArchException.h"

#include <signal.h>
#include <time.h>

#define SIGWAKEUP SIGUSR1

static void setSignalSet(sigset_t *sigset)
{
  sigemptyset(sigset);
  sigaddset(sigset, SIGHUP);
  sigaddset(sigset, SIGINT);
  sigaddset(sigset, SIGTERM);
  sigaddset(sigset, SIGUSR2);
}

//
// ArchThreadImpl
//

class ArchThreadImpl
{
public:
  ArchThreadImpl() = default;

public:
  int m_refCount = 1;
  IArchMultithread::ThreadID m_id = 0;
  pthread_t m_thread;
  IArchMultithread::ThreadFunc m_func = nullptr;
  void *m_userData = nullptr;
  bool m_cancel = false;
  bool m_cancelling = false;
  bool m_exited = false;
  void *m_result = nullptr;
  std::shared_ptr<void> m_networkData;
};

namespace {

//! Lets go of the entry of a thread we did not start (Qt, std::thread) when it
//! ends. Otherwise the entry stays, and a later thread that gets the same
//! pthread_t is taken for the old one: cancelling or waking it goes wrong.
struct ForeignThread
{
  ~ForeignThread()
  {
    if (auto *mt = ArchMultithreadPosix::getInstance(); mt != nullptr && m_thread != nullptr) {
      mt->foreignThreadEnded(m_thread);
    }
  }

  ArchThread m_thread = nullptr;
};

thread_local ForeignThread t_foreignThread;

} // namespace

//
// ArchMultithreadPosix
//

std::atomic<ArchMultithreadPosix *> ArchMultithreadPosix::s_instance = nullptr;

ArchMultithreadPosix::ArchMultithreadPosix()
{
  assert(s_instance == nullptr);

  s_instance = this;

  // no signal handlers
  for (size_t i = 0; i < static_cast<size_t>(ThreadSignal::MaxSignals); ++i) {
    m_signalFunc[i] = nullptr;
    m_signalUserData[i] = nullptr;
  }

  // create thread for calling (main) thread and add it to our
  // list.  no need to lock the mutex since we're the only thread.
  m_mainThread = new ArchThreadImpl;
  m_mainThread->m_thread = pthread_self();
  insert(m_mainThread);

  // install SIGWAKEUP handler.  this causes SIGWAKEUP to interrupt
  // system calls.  we use that when cancelling a thread to force it
  // to wake up immediately if it's blocked in a system call.  we
  // won't need this until another thread is created but it's fine
  // to install it now.
  struct sigaction act;
  sigemptyset(&act.sa_mask);
#if defined(SA_INTERRUPT)
  act.sa_flags = SA_INTERRUPT;
#else
  act.sa_flags = 0;
#endif
  act.sa_handler = &threadCancel;
  sigaction(SIGWAKEUP, &act, nullptr);

  // set desired signal dispositions.  let SIGWAKEUP through but
  // ignore SIGPIPE (we'll handle EPIPE).
  sigset_t sigset;
  sigemptyset(&sigset);
  sigaddset(&sigset, SIGWAKEUP);
  pthread_sigmask(SIG_UNBLOCK, &sigset, nullptr);
  sigemptyset(&sigset);
  sigaddset(&sigset, SIGPIPE);
  pthread_sigmask(SIG_BLOCK, &sigset, nullptr);
}

ArchMultithreadPosix::~ArchMultithreadPosix()
{
  assert(s_instance != nullptr);
  s_instance = nullptr;
}

void *ArchMultithreadPosix::setNetworkDataForThread(ArchThread thread, std::shared_ptr<void> data)
{
  std::scoped_lock lock{m_threadMutex};
  if (thread->m_networkData == nullptr) {
    thread->m_networkData = std::move(data);
  }
  return thread->m_networkData.get();
}

void *ArchMultithreadPosix::getNetworkDataForThread(ArchThread thread)
{
  std::scoped_lock lock{m_threadMutex};
  return thread->m_networkData.get();
}

ArchMultithreadPosix *ArchMultithreadPosix::getInstance()
{
  return s_instance;
}

ArchThread ArchMultithreadPosix::newThread(ThreadFunc func, void *data)
{
  assert(func != nullptr);

  // initialize signal handler.  we do this here instead of the
  // constructor so we can avoid daemonizing (using fork())
  // when there are multiple threads.  clients can safely
  // use condition variables and mutexes before creating a
  // new thread and they can safely use the only thread
  // they have access to, the main thread, so they really
  // can't tell the difference.
  std::call_once(m_signalHandlerStarted, [this] { startSignalHandler(); });

  // note that the child thread will wait until we release this mutex
  std::scoped_lock lock{m_threadMutex};

  // create thread impl for new thread
  auto *thread = new ArchThreadImpl;
  thread->m_func = func;
  thread->m_userData = data;

  // create the thread.  pthread_create() on RedHat 7.2 smp fails
  // if passed a nullptr attr so use a default attr.
  pthread_attr_t attr;
  int status = pthread_attr_init(&attr);
  if (status == 0) {
    status = pthread_create(&thread->m_thread, &attr, &ArchMultithreadPosix::threadFunc, thread);
    pthread_attr_destroy(&attr);
  }

  // check if thread was started
  if (status != 0) {
    // failed to start thread so clean up
    delete thread;
    thread = nullptr;
  } else {
    // add thread to list
    insert(thread);

    // increment ref count to account for the thread itself
    refThread(thread);
  }

  return thread;
}

ArchThread ArchMultithreadPosix::newCurrentThread()
{
  std::scoped_lock lock{m_threadMutex};
  ArchThreadImpl *thread = findCurrentNoRef();
  refThread(thread);
  return thread;
}

void ArchMultithreadPosix::closeThread(ArchThread thread)
{
  assert(thread != nullptr);

  // decrement ref count and clean up thread if no more references.  this is
  // one step under the lock: otherwise another thread could still find the
  // thread in the list, and use it after it was deleted.
  {
    std::scoped_lock lock{m_threadMutex};
    if (--thread->m_refCount != 0) {
      return;
    }
    erase(thread);
  }

  // detach from thread (unless it's one we did not start)
  if (thread->m_func != nullptr) {
    pthread_detach(thread->m_thread);
  }

  // done with thread
  delete thread;
}

ArchThread ArchMultithreadPosix::copyThread(ArchThread thread)
{
  std::scoped_lock lock{m_threadMutex};
  refThread(thread);
  return thread;
}

void ArchMultithreadPosix::cancelThread(ArchThread thread)
{
  assert(thread != nullptr);

  // set cancel flag if thread can be cancelled, and force it to exit system
  // calls.  with the lock held: a thread we did not start is gone, and its
  // pthread_t with it, as soon as it could set m_exited.
  std::scoped_lock lock{m_threadMutex};
  if (!thread->m_exited && !thread->m_cancelling) {
    thread->m_cancel = true;
    pthread_kill(thread->m_thread, SIGWAKEUP);
  }
}

void ArchMultithreadPosix::setPriorityOfThread(ArchThread thread, int /*n*/)
{
  assert(thread != nullptr);

  // FIXME
}

void ArchMultithreadPosix::testCancelThread()
{
  // find current thread
  ArchThreadImpl *thread = nullptr;
  {
    std::scoped_lock lock{m_threadMutex};
    thread = findCurrentNoRef();
  }
  // test cancel on thread
  testCancelThreadImpl(thread);
}

bool ArchMultithreadPosix::wait(ArchThread target, double timeout)
{
  assert(target != nullptr);

  ArchThreadImpl *self = nullptr;
  {
    std::scoped_lock lock{m_threadMutex};
    // find current thread
    self = findCurrentNoRef();
    // ignore wait if trying to wait on ourself
    if (target == self) {
      return false;
    }
    // ref the target so it can't go away while we're watching it
    refThread(target);
  }

  try {
    // do first test regardless of timeout
    testCancelThreadImpl(self);
    if (isExitedThread(target)) {
      closeThread(target);
      return true;
    }

    // wait and repeat test if there's a timeout
    if (timeout != 0.0) {
      const double start = Arch::time();
      do {
        // wait a little
        Arch::sleep(0.05);

        // repeat test
        testCancelThreadImpl(self);
        if (isExitedThread(target)) {
          closeThread(target);
          return true;
        }

        // repeat wait and test until timed out
      } while (timeout < 0.0 || (Arch::time() - start) <= timeout);
    }

    closeThread(target);
    return false;
  } catch (...) {
    closeThread(target);
    throw;
  }
}

bool ArchMultithreadPosix::isSameThread(ArchThread thread1, ArchThread thread2)
{
  return (thread1 == thread2);
}

bool ArchMultithreadPosix::isExitedThread(ArchThread thread)
{
  std::scoped_lock lock{m_threadMutex};
  return thread->m_exited;
}

void *ArchMultithreadPosix::getResultOfThread(ArchThread thread)
{
  std::scoped_lock lock{m_threadMutex};
  return thread->m_result;
}

IArchMultithread::ThreadID ArchMultithreadPosix::getIDOfThread(ArchThread thread)
{
  return thread->m_id;
}

void ArchMultithreadPosix::setSignalHandler(ThreadSignal signal, SignalFunc func, void *userData)
{
  // waits for a running handler, so its user data can go away afterwards
  std::scoped_lock lock{m_signalMutex};
  const auto index = static_cast<int>(signal);
  m_signalFunc[index] = func;
  m_signalUserData[index] = userData;
}

void ArchMultithreadPosix::raiseSignal(ThreadSignal signal)
{
  using enum ThreadSignal;

  // not the thread mutex: the handler and cancelThread() need that one
  std::scoped_lock lock{m_signalMutex};
  const auto index = static_cast<int>(signal);
  if (m_signalFunc[index] != nullptr) {
    m_signalFunc[index](signal, m_signalUserData[index]);
    pthread_kill(m_mainThread->m_thread, SIGWAKEUP);
  } else if (signal == Interrupt || signal == Terminate) {
    ARCH->cancelThread(m_mainThread);
  }
}

void ArchMultithreadPosix::startSignalHandler()
{
  // set signal mask.  the main thread blocks these signals and
  // the signal handler thread will listen for them.
  sigset_t sigset;
  sigset_t oldsigset;
  setSignalSet(&sigset);
  pthread_sigmask(SIG_BLOCK, &sigset, &oldsigset);

  // fire up the INT and TERM signal handler thread.  we could
  // instead arrange to catch and handle these signals but
  // we'd be unable to cancel the main thread since no pthread
  // calls are allowed in a signal handler.
  pthread_attr_t attr;
  int status = pthread_attr_init(&attr);
  if (status == 0) {
    status = pthread_create(&m_signalThread, &attr, &ArchMultithreadPosix::threadSignalHandler, nullptr);
    pthread_attr_destroy(&attr);
  }
  if (status != 0) {
    // can't create thread to wait for signal so don't block
    // the signals.
    pthread_sigmask(SIG_UNBLOCK, &oldsigset, nullptr);
  }
}

void ArchMultithreadPosix::foreignThreadEnded(ArchThread thread)
{
  {
    std::scoped_lock lock{m_threadMutex};
    thread->m_exited = true;
    erase(thread); // others may still hold it
  }
  closeThread(thread);
}

ArchThreadImpl *ArchMultithreadPosix::findCurrentNoRef()
{
  ArchThreadImpl *impl = findNoRef(pthread_self());
  if (impl == nullptr) {
    // create thread for calling thread which isn't in our list and
    // add it to the list. this can happen when a foreign thread
    // (e.g. a Qt thread) calls into the arch layer.
    impl = new ArchThreadImpl;
    impl->m_thread = pthread_self();
    insert(impl);
    t_foreignThread.m_thread = impl;
  }
  return impl;
}

ArchThreadImpl *ArchMultithreadPosix::findNoRef(pthread_t thread)
{
  // linear search
  for (ThreadList::const_iterator index = m_threadList.begin(); index != m_threadList.end(); ++index) {
    if ((*index)->m_thread == thread) {
      return *index;
    }
  }
  return nullptr;
}

void ArchMultithreadPosix::insert(ArchThreadImpl *thread)
{
  assert(thread != nullptr);

  // thread shouldn't already be on the list
  assert(findNoRef(thread->m_thread) == nullptr);

  // set thread id.  note that we don't worry about m_nextID
  // wrapping back to 0 and duplicating thread ID's since the
  // likelihood of deskflow running that long is vanishingly
  // small.
  thread->m_id = ++m_nextID;

  // append to list
  m_threadList.push_back(thread);
}

void ArchMultithreadPosix::erase(const ArchThreadImpl *thread)
{
  for (auto index = m_threadList.begin(); index != m_threadList.end(); ++index) {
    if (*index == thread) {
      m_threadList.erase(index);
      break;
    }
  }
}

void ArchMultithreadPosix::refThread(ArchThreadImpl *thread)
{
  assert(thread != nullptr);
  ++thread->m_refCount;
}

void ArchMultithreadPosix::testCancelThreadImpl(ArchThreadImpl *thread)
{
  assert(thread != nullptr);

  // update cancel state
  std::scoped_lock lock{m_threadMutex};
  bool cancel = false;
  if (thread->m_cancel && !thread->m_cancelling) {
    thread->m_cancelling = true;
    thread->m_cancel = false;
    cancel = true;
  }

  // unwind thread's stack if cancelling
  if (cancel) {
    throw ThreadCancelException();
  }
}

void *ArchMultithreadPosix::threadFunc(void *vrep)
{
  // get the thread
  auto *thread = static_cast<ArchThreadImpl *>(vrep);

  // setup pthreads
  pthread_setcancelstate(PTHREAD_CANCEL_DISABLE, nullptr);
  pthread_setcanceltype(PTHREAD_CANCEL_DEFERRED, nullptr);

  // run thread
  getInstance()->doThreadFunc(thread);

  // terminate the thread
  return nullptr;
}

void ArchMultithreadPosix::doThreadFunc(ArchThread thread)
{
  // default priority is slightly below normal
  setPriorityOfThread(thread, 1);

  // wait for parent to initialize this object
  {
    std::scoped_lock lock{m_threadMutex};
  }

  void *result = nullptr;
  try {
    // go
    result = (*thread->m_func)(thread->m_userData);
  }

  catch (ThreadCancelException &) {
    // client called cancel()
    // set base value
    result = nullptr;
  } catch (...) {
    // note -- don't catch (...) to avoid masking bugs
    {
      std::scoped_lock lock{m_threadMutex};
      thread->m_exited = true;
    }
    closeThread(thread);
    throw;
  }

  // thread has exited
  {
    std::scoped_lock lock{m_threadMutex};
    thread->m_result = result;
    thread->m_exited = true;
  }

  // done with thread
  closeThread(thread);
}

void ArchMultithreadPosix::threadCancel(int)
{
  // do nothing
}

void *ArchMultithreadPosix::threadSignalHandler(void *)
{
  // detach
  pthread_detach(pthread_self());

  // add signal to mask
  sigset_t sigset;
  setSignalSet(&sigset);

  // also wait on SIGABRT.  on linux (others?) this thread (process)
  // will persist after all the other threads evaporate due to an
  // assert unless we wait on SIGABRT.  that means our resources (like
  // the socket we're listening on) are not released and never will be
  // until the lingering thread is killed.  i don't know why sigwait()
  // should protect the thread from being killed.  note that sigwait()
  // doesn't actually return if we receive SIGABRT and, for some
  // reason, we don't have to block SIGABRT.
  sigaddset(&sigset, SIGABRT);

  // we exit the loop via thread cancellation in sigwait()
  for (;;) {
    // wait
    int signal = 0;
    sigwait(&sigset, &signal);

    // if we get here then the signal was raised
    switch (signal) {
      using enum ThreadSignal;
    case SIGINT:
      ARCH->raiseSignal(Interrupt);
      break;

    case SIGTERM:
      ARCH->raiseSignal(Terminate);
      break;

    case SIGHUP:
      ARCH->raiseSignal(Hangup);
      break;

    case SIGUSR2:
      ARCH->raiseSignal(User);
      break;

    default:
      // ignore
      break;
    }
  }

  return nullptr;
}
