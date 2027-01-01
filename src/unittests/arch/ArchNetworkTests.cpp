/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "arch/Arch.h"
#include "arch/ArchException.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <exception>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

namespace {
using AddressFamily = IArchNetwork::AddressFamily;
using PollEntry = IArchNetwork::PollEntry;
using PollEventMask = IArchNetwork::PollEventMask;
constexpr int kTimeoutMs = 2000;

struct SocketDeleter
{
  void operator()(ArchSocket socket) const noexcept
  {
    try {
      ARCH->closeSocket(socket);
    } catch (const std::exception &error) {
      std::fprintf(stderr, "cannot close test socket: %s\n", error.what());
      std::abort();
    }
  }
};

struct AddressDeleter
{
  void operator()(ArchNetAddress address) const
  {
    ARCH->closeAddr(address);
  }
};

using Socket = std::unique_ptr<ArchSocketImpl, SocketDeleter>;
using Address = std::unique_ptr<ArchNetAddressImpl, AddressDeleter>;

class NumericAddresses
{
public:
  explicit NumericAddresses(const std::string &literal) : m_addresses(ARCH->nameToAddr(literal))
  {
  }

  ~NumericAddresses()
  {
    for (auto address : m_addresses) {
      ARCH->closeAddr(address);
    }
  }

  NumericAddresses(const NumericAddresses &) = delete;
  NumericAddresses &operator=(const NumericAddresses &) = delete;

  const std::vector<ArchNetAddress> &get() const
  {
    return m_addresses;
  }

private:
  std::vector<ArchNetAddress> m_addresses;
};

//! The other end of a connection: a socket of macOS, without our code
class Peer
{
public:
  explicit Peer(int socket) : m_socket(socket)
  {
  }
  ~Peer()
  {
    ::close(m_socket);
  }
  Peer(const Peer &) = delete;
  Peer &operator=(const Peer &) = delete;

  bool write(const std::string &data) const
  {
    return ::send(m_socket, data.data(), data.size(), 0) == static_cast<ssize_t>(data.size());
  }

  //! Less than @p size bytes if there are no more in time
  std::string read(size_t size) const
  {
    std::string data(size + 1, '\0');
    size_t received = 0;
    pollfd poll{m_socket, POLLIN, 0};
    while (received < size && ::poll(&poll, 1, kTimeoutMs) == 1) {
      const auto count = ::recv(m_socket, data.data() + received, data.size() - received, 0);
      if (count <= 0)
        break;
      received += count;
    }
    data.resize(received);
    return data;
  }

private:
  int m_socket;
};

class LoopbackConnection
{
public:
  LoopbackConnection()
  {
    try {
      open();
    } catch (const std::exception &exception) {
      error = exception.what();
    }
  }

  Socket socket;
  std::unique_ptr<Peer> peer;
  std::string error;

private:
  void open()
  {
    const Listener listener;
    NumericAddresses addresses("::1");
    auto address = addresses.get().at(0);
    ARCH->setAddrPort(address, listener.port);
    socket.reset(ARCH->newSocket(AddressFamily::INet6, IArchNetwork::SocketType::Stream));
    if (!ARCH->connectSocket(socket.get(), address)) {
      PollEntry entry{socket.get(), PollEventMask::Out, 0};
      if (ARCH->pollSocket(&entry, 1, kTimeoutMs / 1000.0) != 1 || (entry.m_revents & PollEventMask::Out) == 0)
        throw std::runtime_error("loopback connection did not become writable");
    }
    ARCH->throwErrorOnSocket(socket.get());

    pollfd poll{listener.socket, POLLIN, 0};
    if (::poll(&poll, 1, kTimeoutMs) != 1)
      throw std::runtime_error("loopback server did not receive a connection");
    peer = std::make_unique<Peer>(::accept(listener.socket, nullptr, nullptr));
  }

  struct Listener
  {
    Listener() : socket(::socket(AF_INET6, SOCK_STREAM, 0))
    {
      sockaddr_in6 address{};
      address.sin6_family = AF_INET6;
      address.sin6_addr = in6addr_loopback;
      socklen_t size = sizeof(address);
      auto *plain = reinterpret_cast<sockaddr *>(&address);
      if (::bind(socket, plain, size) != 0 || ::listen(socket, 1) != 0 || ::getsockname(socket, plain, &size) != 0)
        throw std::runtime_error("loopback server cannot listen");
      port = ntohs(address.sin6_port);
    }
    ~Listener()
    {
      ::close(socket);
    }
    int socket;
    int port = 0;
  };
};

class Timer
{
public:
  //! Milliseconds
  long elapsed() const
  {
    const auto time = std::chrono::steady_clock::now() - m_start;
    return std::chrono::duration_cast<std::chrono::milliseconds>(time).count();
  }

private:
  std::chrono::steady_clock::time_point m_start = std::chrono::steady_clock::now();
};

std::string payload()
{
  std::string data;
  for (int i = 0; i < 257; ++i)
    data += static_cast<char>(i % 251);
  return data;
}

size_t writeAll(ArchSocket socket, const std::string &data)
{
  const Timer timer;
  size_t written = 0;
  while (written < data.size() && timer.elapsed() < kTimeoutMs) {
    PollEntry entry{socket, PollEventMask::Out, 0};
    if (ARCH->pollSocket(&entry, 1, 0.05) == 0) {
      continue;
    }
    ARCH->throwErrorOnSocket(socket);
    if ((entry.m_revents & PollEventMask::Out) != 0) {
      const auto chunk = std::min<size_t>(7, data.size() - written);
      written += ARCH->writeSocket(socket, data.data() + written, chunk);
    }
  }
  return written;
}

std::string readAll(ArchSocket socket, size_t size)
{
  const Timer timer;
  std::string received;
  std::array<char, 7> buffer;
  while (received.size() < size && timer.elapsed() < kTimeoutMs) {
    const auto count = ARCH->readSocket(socket, buffer.data(), buffer.size());
    if (count != 0) {
      received.append(buffer.data(), count);
      continue;
    }
    PollEntry entry{socket, PollEventMask::In, 0};
    ARCH->pollSocket(&entry, 1, 0.05);
    ARCH->throwErrorOnSocket(socket);
  }
  return received;
}

class PollWorker
{
public:
  explicit PollWorker(ArchSocket socket) : m_socket(socket), m_thread(ARCH->newThread(run, this))
  {
  }

  ~PollWorker()
  {
    // The worker's poll has a finite timeout even if unblocking is broken.
    if (!join()) {
      std::fprintf(stderr, "polling worker did not exit within its cleanup deadline\n");
      std::abort();
    }
  }

  PollWorker(const PollWorker &) = delete;
  PollWorker &operator=(const PollWorker &) = delete;

  ArchThread thread() const
  {
    return m_thread;
  }

  bool waitReady()
  {
    std::unique_lock lock(m_mutex);
    m_condition.wait_for(lock, std::chrono::milliseconds(kTimeoutMs), [this] { return m_ready || m_finished; });
    return m_ready;
  }

  bool waitFinished(std::chrono::milliseconds timeout)
  {
    std::unique_lock lock(m_mutex);
    return m_condition.wait_for(lock, timeout, [this] { return m_finished; });
  }

  bool join()
  {
    if (m_thread == nullptr) {
      return true;
    }
    if (!ARCH->wait(m_thread, 7.0)) {
      return false;
    }
    ARCH->closeThread(m_thread);
    m_thread = nullptr;
    return true;
  }

  int result = -1;
  unsigned short events = 0;
  std::exception_ptr error;

private:
  static void *run(void *context)
  {
    auto &worker = *static_cast<PollWorker *>(context);
    try {
      PollEntry entry{worker.m_socket, PollEventMask::In, 0};
      // Create this thread's wakeup pipe/event before allowing another thread to signal it.
      if (ARCH->pollSocket(&entry, 1, 0.0) != 0 || entry.m_revents != 0) {
        throw std::runtime_error("Polling worker requires a quiet connected socket");
      }
      {
        std::scoped_lock lock(worker.m_mutex);
        worker.m_ready = true;
      }
      worker.m_condition.notify_all();
      worker.result = ARCH->pollSocket(&entry, 1, 5.0);
      worker.events = entry.m_revents;
    } catch (const ThreadException &) {
      throw;
    } catch (...) {
      worker.error = std::current_exception();
    }
    {
      std::scoped_lock lock(worker.m_mutex);
      worker.m_finished = true;
    }
    worker.m_condition.notify_all();
    return nullptr;
  }

  ArchSocket m_socket;
  std::mutex m_mutex;
  std::condition_variable m_condition;
  bool m_ready = false;
  bool m_finished = false;
  ArchThread m_thread;
};
} // namespace

namespace {

Arch s_arch;

} // namespace

SETUP()
{
  s_arch.init();
}

TEST(newAnyAddr_preservesFamilyAndZeroPort)
{
  const struct
  {
    const char *caseName;
    AddressFamily family;
    const char *literal;
  } cases[] = {
      {"IPv4", AddressFamily::INet, "0.0.0.0"},
      {"IPv6", AddressFamily::INet6, "::"},
  };
  for (const auto &[caseName, family, literal] : cases) {
    const test::Case named(caseName);
    Address address(ARCH->newAnyAddr(family));

    CHECK(address);
    CHECK_EQUAL(ARCH->getAddrFamily(address.get()), family);
    CHECK_EQUAL(ARCH->getAddrPort(address.get()), 0);
    CHECK_EQUAL(ARCH->addrToString(address.get()), literal);
    if (family == AddressFamily::INet) {
      CHECK(ARCH->isAnyAddr(address.get()));
    }
  }
}

TEST(nameToAddr_numericLoopbackIsNotAny)
{
  const struct
  {
    const char *caseName;
    AddressFamily family;
    const char *literal;
  } cases[] = {
      {"IPv4", AddressFamily::INet, "127.0.0.1"},
      {"IPv6", AddressFamily::INet6, "::1"},
  };
  for (const auto &[caseName, family, literal] : cases) {
    const test::Case named(caseName);
    NumericAddresses addresses(literal);

    CHECK(!addresses.get().empty());
    for (auto address : addresses.get()) {
      CHECK_EQUAL(ARCH->getAddrFamily(address), family);
      CHECK_EQUAL(ARCH->addrToString(address), literal);
      CHECK(!ARCH->isAnyAddr(address));
    }
  }
}

TEST(copyAddr_preservesValueAndHasIndependentPort)
{
  const struct
  {
    const char *caseName;
    AddressFamily family;
    const char *literal;
  } cases[] = {
      {"IPv4", AddressFamily::INet, "127.0.0.1"},
      {"IPv6", AddressFamily::INet6, "::1"},
  };
  for (const auto &[caseName, family, literal] : cases) {
    const test::Case named(caseName);
    NumericAddresses addresses(literal);
    CHECK(!addresses.get().empty());
    const auto original = addresses.get().front();
    ARCH->setAddrPort(original, 1);
    Address copy(ARCH->copyAddr(original));

    CHECK(copy.get() != original);
    CHECK(ARCH->isEqualAddr(original, copy.get()));
    CHECK_EQUAL(ARCH->getAddrFamily(copy.get()), family);
    CHECK_EQUAL(ARCH->addrToString(copy.get()), literal);
    CHECK_EQUAL(ARCH->getAddrPort(copy.get()), 1);
    ARCH->setAddrPort(copy.get(), 65535);
    CHECK_EQUAL(ARCH->getAddrPort(copy.get()), 65535);
    CHECK_EQUAL(ARCH->getAddrPort(original), 1);
    CHECK(!ARCH->isEqualAddr(original, copy.get()));
  }
}

TEST(pollSocket_zeroEntriesAndZeroTimeout_returnsZero)
{
  CHECK_EQUAL(ARCH->pollSocket(nullptr, 0, 0.0), 0);
}

TEST(pollSocket_noData_timesOutAndClearsEvents)
{
  LoopbackConnection connection;
  CHECK_EQUAL(connection.error, "");
  PollEntry entry{connection.socket.get(), PollEventMask::In, PollEventMask::In | PollEventMask::Out};
  const Timer timer;

  CHECK_EQUAL(ARCH->pollSocket(&entry, 1, 0.025), 0);
  CHECK_EQUAL(entry.m_revents, 0);
  CHECK(timer.elapsed() >= 10);
}

TEST(pollSocket_connectedSocket_remainsWritable)
{
  LoopbackConnection connection;
  CHECK_EQUAL(connection.error, "");
  PollEntry entry{connection.socket.get(), PollEventMask::Out, PollEventMask::Invalid};

  for (int attempt = 0; attempt < 2; ++attempt) {
    CHECK_EQUAL(ARCH->pollSocket(&entry, 1, kTimeoutMs / 1000.0), 1);
    CHECK_EQUAL(entry.m_revents, PollEventMask::Out);
    ARCH->throwErrorOnSocket(connection.socket.get());
  }
}

TEST(readSocket_receivesExactPayloadInSmallChunks)
{
  LoopbackConnection connection;
  CHECK_EQUAL(connection.error, "");
  const auto expected = payload();
  CHECK(connection.peer->write(expected));
  PollEntry entry{connection.socket.get(), PollEventMask::In, PollEventMask::Invalid};

  CHECK_EQUAL(ARCH->pollSocket(&entry, 1, kTimeoutMs / 1000.0), 1);
  CHECK_EQUAL(entry.m_revents, PollEventMask::In);
  CHECK_EQUAL(readAll(connection.socket.get(), expected.size()), expected);
  CHECK_EQUAL(ARCH->pollSocket(&entry, 1, 0.0), 0);
  CHECK_EQUAL(entry.m_revents, 0);
  char byte;
  CHECK_EQUAL(ARCH->readSocket(connection.socket.get(), &byte, 1), size_t(0));
}

TEST(writeSocket_sendsExactPayloadInSmallChunks)
{
  LoopbackConnection connection;
  CHECK_EQUAL(connection.error, "");
  const auto expected = payload();

  CHECK_EQUAL(writeAll(connection.socket.get(), expected), expected.size());
  CHECK_EQUAL(connection.peer->read(expected.size()), expected);
}

TEST(pollSocket_multipleReadableSockets_countsSockets)
{
  LoopbackConnection first;
  LoopbackConnection second;
  CHECK_EQUAL(first.error, "");
  CHECK_EQUAL(second.error, "");
  CHECK(first.peer->write("a"));
  CHECK(second.peer->write("b"));
  std::array<PollEntry, 2> entries{
      {{first.socket.get(), PollEventMask::In | PollEventMask::Out, 0},
       {second.socket.get(), PollEventMask::In | PollEventMask::Out, 0}}
  };

  std::array<unsigned short, 2> observedEvents{};
  const Timer timer;
  while (timer.elapsed() < kTimeoutMs) {
    CHECK_EQUAL(ARCH->pollSocket(entries.data(), static_cast<int>(entries.size()), 0.0), 2);
    for (size_t i = 0; i < entries.size(); ++i) {
      CHECK_EQUAL(entries[i].m_revents & PollEventMask::Out, PollEventMask::Out);
      observedEvents[i] |= entries[i].m_revents;
    }
    if ((observedEvents[0] & PollEventMask::In) != 0 && (observedEvents[1] & PollEventMask::In) != 0) {
      break;
    }
    test::wait(std::chrono::milliseconds(1));
  }
  for (const auto events : observedEvents) {
    CHECK_EQUAL(events, PollEventMask::In | PollEventMask::Out);
  }
  CHECK_EQUAL(readAll(first.socket.get(), 1), "a");
  CHECK_EQUAL(readAll(second.socket.get(), 1), "b");
}

TEST(copySocket_keepsConnectionAliveAfterOriginalClose)
{
  LoopbackConnection connection;
  CHECK_EQUAL(connection.error, "");
  Socket copy(ARCH->copySocket(connection.socket.get()));
  connection.socket.reset();
  const std::string expected("The copied socket still owns the connection.");

  CHECK_EQUAL(writeAll(copy.get(), expected), expected.size());
  CHECK_EQUAL(connection.peer->read(expected.size()), expected);
}

TEST(setNoDelayOnSocket_returnsPreviousValue)
{
  LoopbackConnection connection;
  CHECK_EQUAL(connection.error, "");

  ARCH->setNoDelayOnSocket(connection.socket.get(), true);
  CHECK(ARCH->setNoDelayOnSocket(connection.socket.get(), false));
  CHECK(!ARCH->setNoDelayOnSocket(connection.socket.get(), true));
  ARCH->setKeepAliveOnSocket(connection.socket.get(), true);
  ARCH->setKeepAliveOnSocket(connection.socket.get(), false);
}

TEST(setKeepAliveOnSocket_nullSocket_throwsSupportError)
{
  CHECK_THROWS(ArchNetworkSupportException, ARCH->setKeepAliveOnSocket(nullptr, true));
}

TEST(unblockPollSocket_wakesPollingThread)
{
  LoopbackConnection connection;
  CHECK_EQUAL(connection.error, "");
  PollWorker worker(connection.socket.get());
  CHECK(worker.thread() != nullptr);
  const bool ready = worker.waitReady();
  const bool finishedEarly = ready && worker.waitFinished(std::chrono::milliseconds(30));
  bool unblocked = false;
  if (ready && !finishedEarly) {
    const Timer timer;
    // Readiness precedes the blocking call; repeat signals to cover that scheduling gap.
    while (timer.elapsed() < kTimeoutMs) {
      ARCH->unblockPollSocket(worker.thread());
      if (worker.waitFinished(std::chrono::milliseconds(20))) {
        unblocked = true;
        break;
      }
    }
  }
  const bool joined = worker.join();

  CHECK(joined);
  CHECK(ready);
  CHECK(!finishedEarly);
  CHECK(unblocked);
  CHECK(!worker.error);
  CHECK_EQUAL(worker.result, 0);
  CHECK_EQUAL(worker.events, 0);
}

// The thread that serves all connections is woken when one is added. It slept
// on if that came before its first poll.
TEST(unblockPollSocket_beforeFirstPoll_wakesThatPoll)
{
  LoopbackConnection connection;
  CHECK_EQUAL(connection.error, "");
  struct Context
  {
    PollEntry entry;
    std::atomic<bool> unblocked = false;
    std::atomic<long> elapsed = -1;
  } context{{connection.socket.get(), PollEventMask::In, 0}};
  auto *thread = ARCH->newThread(
      [](void *data) -> void * {
        auto &shared = *static_cast<Context *>(data);
        while (!shared.unblocked) {
          std::this_thread::yield();
        }
        const Timer timer;
        ARCH->pollSocket(&shared.entry, 1, 3.0);
        shared.elapsed = timer.elapsed();
        return nullptr;
      },
      &context
  );

  ARCH->unblockPollSocket(thread);
  context.unblocked = true;
  CHECK(ARCH->wait(thread, 7.0));
  ARCH->closeThread(thread);

  CHECK(context.elapsed < 1500);
}

TEST(pollSocket_inThreadThatEnds_leavesNoOpenFiles)
{
  LoopbackConnection connection;
  CHECK_EQUAL(connection.error, "");
  const auto openFiles = [] {
    int count = 0;
    for (int fd = 0; fd < 1024; ++fd) {
      count += ::fcntl(fd, F_GETFD) != -1 ? 1 : 0;
    }
    return count;
  };
  PollEntry entry{connection.socket.get(), PollEventMask::In, 0};
  ARCH->pollSocket(&entry, 1, 0.0); // this thread keeps its own
  const int before = openFiles();

  for (int i = 0; i < 5; ++i) {
    auto *thread = ARCH->newThread(
        [](void *data) -> void * {
          ARCH->pollSocket(static_cast<PollEntry *>(data), 1, 0.0);
          return nullptr;
        },
        &entry
    );
    CHECK(ARCH->wait(thread, 7.0));
    ARCH->closeThread(thread);
  }

  // the thread lets go of itself just after it can be waited for
  CHECK_SOON(openFiles() == before);
}
