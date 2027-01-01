/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 A. Ichou
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control file added: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "../Test.h"
#include "arch/Arch.h"
#include "base/Log.h"

#include "base/EventQueue.h"
#include "common/Settings.h"
#include "deskflow/ipc/CoreIpcServer.h"
#include "net/FingerprintDatabase.h"
#include "net/IDataSocket.h"
#include "net/IListenSocket.h"
#include "net/NetworkAddress.h"
#include "net/SecureUtils.h"
#include "net/SocketMultiplexer.h"
#include "net/TCPSocketFactory.h"

#include <arpa/inet.h>
#include <atomic>
#include <cstdio>
#include <functional>
#include <memory>
#include <netinet/in.h>
#include <openssl/pem.h>
#include <random>
#include <string>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace {

Arch s_arch;
Log s_log;

} // namespace

namespace {

//! What a computer has in its list of trusted peers
enum class Trust
{
  Peer,
  OnlyOther,
  EmptyFile,
  NoFile
};

//! A port nothing listens on
int freePort()
{
  const int probe = ::socket(AF_INET, SOCK_STREAM, 0);
  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  socklen_t size = sizeof(address);
  int port = 0;
  if (::bind(probe, reinterpret_cast<sockaddr *>(&address), size) == 0 &&
      ::getsockname(probe, reinterpret_cast<sockaddr *>(&address), &size) == 0) {
    port = ntohs(address.sin_port);
  }
  ::close(probe);
  return port;
}

std::string randomData(size_t size)
{
  std::mt19937 random(static_cast<unsigned>(size));
  std::string data(size, '\0');
  for (auto &byte : data) {
    byte = static_cast<char>(random());
  }
  return data;
}

Fingerprint ownFingerprint()
{
  const auto path = Settings::value(Settings::Security::Certificate).toString();
  FILE *file = std::fopen(path.c_str(), "r");
  if (file == nullptr) {
    return {};
  }
  X509 *certificate = PEM_read_X509(file, nullptr, nullptr, nullptr);
  std::fclose(file);
  const auto fingerprint = deskflow::sslCertFingerprint(certificate, Fingerprint::Type::Sha256);
  X509_free(certificate);
  return fingerprint;
}

//! Both ends use the same certificate here, so the peer's is the own one.
void setTrust(const std::string &path, Trust trust)
{
  std::filesystem::remove(path);
  if (trust == Trust::NoFile) {
    return;
  }
  FingerprintDatabase database;
  if (trust == Trust::Peer) {
    database.addTrusted(ownFingerprint());
  } else if (trust == Trust::OnlyOther) {
    database.addTrusted({Fingerprint::Type::Sha256, std::string(32, 'x')});
  }
  database.write(path);
}

//! One end of a connection
struct End
{
  std::unique_ptr<IDataSocket> m_socket;
  std::string m_received;
  bool m_ready = false;   //!< connected, and over TLS also trusted
  bool m_closed = false;  //!< failed or disconnected
  bool m_refused = false; //!< by the server, which then lets go of it
};

//! A server that listens on this computer
class Network
{
public:
  explicit Network(SecurityLevel level) : m_level(level), m_factory(&m_events, &m_multiplexer)
  {
    // the queue only takes events once it ran
    m_events.addEvent(Event(EventTypes::Quit));
    m_events.loop();

    m_address = NetworkAddress("127.0.0.1", freePort());
    m_address.resolve();
  }

  ~Network()
  {
    m_ends.clear();
    m_listener.reset();
  }

  void listen()
  {
    m_listener.reset(m_factory.createListen(IArchNetwork::AddressFamily::INet, m_level));
    m_events.addHandler(EventTypes::ListenSocketConnecting, m_listener->getEventTarget(), [this](const auto &) {
      auto socket = m_listener->accept();
      if (socket != nullptr) {
        // as the server does: without TLS there is nothing to wait for
        auto &end = add(std::move(socket), EventTypes::ClientListenerAccepted);
        end.m_ready = m_level == SecurityLevel::PlainText;
        m_server = &end;
      }
    });
    m_listener->bind(m_address);
  }

  End &connect(SecurityLevel level)
  {
    const auto connected =
        level == SecurityLevel::PlainText ? EventTypes::DataSocketConnected : EventTypes::DataSocketSecureConnected;
    auto &end =
        add(std::unique_ptr<IDataSocket>(m_factory.create(IArchNetwork::AddressFamily::INet, level)), connected);
    end.m_socket->connect(m_address);
    return end;
  }

  //! A connection to the server without a socket of ours
  int connectRaw() const
  {
    const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = htons(static_cast<uint16_t>(m_address.getPort()));
    if (::connect(fd, reinterpret_cast<sockaddr *>(&address), sizeof(address)) != 0) {
      ::close(fd);
      return -1;
    }
    return fd;
  }

  //! Handle events until \p done; false if that takes too long.
  bool waitUntil(const std::function<bool()> &done)
  {
    const double end = Arch::time() + 10;
    while (!done()) {
      if (Arch::time() > end) {
        return false;
      }
      if (Event event; m_events.getEvent(event, 0.01)) {
        m_events.dispatchEvent(event);
        Event::deleteData(event);
      }
    }
    return true;
  }

  //! The server's end of the last connection, once there is one
  End *m_server = nullptr;

private:
  End &add(std::unique_ptr<IDataSocket> socket, EventTypes ready)
  {
    using enum EventTypes;
    auto &end = *m_ends.emplace_back(std::make_unique<End>());
    end.m_socket = std::move(socket);
    void *target = end.m_socket->getEventTarget();
    m_events.addHandler(ready, target, [&end](const auto &) { end.m_ready = true; });
    m_events.addHandler(StreamInputReady, target, [&end](const auto &) {
      char buffer[5000];
      while (const auto size = end.m_socket->read(buffer, sizeof(buffer))) {
        end.m_received.append(buffer, size);
      }
    });
    for (const auto type : {DataSocketConnectionFailed, SocketDisconnected, StreamInputShutdown}) {
      m_events.addHandler(type, target, [&end](const auto &) { end.m_closed = true; });
    }
    m_events.addHandler(ClientListenerDisconnectedOnAccept, target, [&end](const auto &) { end.m_refused = true; });
    return end;
  }

  SecurityLevel m_level;
  EventQueue m_events;
  SocketMultiplexer m_multiplexer;
  TCPSocketFactory m_factory;
  NetworkAddress m_address;
  std::unique_ptr<IListenSocket> m_listener;
  std::vector<std::unique_ptr<End>> m_ends;
};

const struct
{
  const char *name;
  SecurityLevel level;
} s_levels[] = {{"plain", SecurityLevel::PlainText}, {"tls", SecurityLevel::PeerAuth}};

const struct
{
  const char *name;
  Trust trust;
} s_distrust[] = {
    {"only another computer", Trust::OnlyOther}, {"empty list", Trust::EmptyFile}, {"no list yet", Trust::NoFile}
};

} // namespace

SETUP()
{
  s_arch.init();

  std::filesystem::create_directories(Settings::tlsDir());
  deskflow::generatePemSelfSignedCert(Settings::value(Settings::Security::Certificate).toString());
  CHECK(ownFingerprint().isValid());
}

TEST(data_bothWays_arrivesWhole)
{
  for (const auto &[caseName, level] : s_levels) {
    const test::Case named(caseName);
    setTrust(Settings::tlsTrustedServersDb(), Trust::Peer);
    setTrust(Settings::tlsTrustedClientsDb(), Trust::Peer);

    Network network(level);
    network.listen();
    auto &client = network.connect(level);
    CHECK(network.waitUntil([&] {
      return client.m_ready && network.m_server != nullptr && network.m_server->m_ready;
    }));
    auto &server = *network.m_server;

    // more than the sockets buffer, so both have to stop and go on
    const auto toServer = randomData(3'000'000);
    const auto toClient = randomData(2'500'001);
    for (size_t sent = 0; sent < toServer.size(); sent += 70'001) {
      const auto part = toServer.substr(sent, 70'001);
      client.m_socket->write(part.data(), static_cast<uint32_t>(part.size()));
    }
    server.m_socket->write(toClient.data(), static_cast<uint32_t>(toClient.size()));

    CHECK(network.waitUntil([&] {
      return server.m_received.size() >= toServer.size() && client.m_received.size() >= toClient.size();
    }));
    CHECK(server.m_received == toServer);
    CHECK(client.m_received == toClient);
  }
}

TEST(data_overBufferWhileBusy_arrivesWhole)
{
  for (const auto &[caseName, level] : s_levels) {
    const test::Case named(caseName);
    setTrust(Settings::tlsTrustedServersDb(), Trust::Peer);
    setTrust(Settings::tlsTrustedClientsDb(), Trust::Peer);

    Network network(level);
    network.listen();
    auto &client = network.connect(level);
    CHECK(network.waitUntil([&] {
      return client.m_ready && network.m_server != nullptr && network.m_server->m_ready;
    }));

    // The socket stops reading at 1 MB, here with the last bytes already taken
    // from the network by TLS: nothing more arrives to make it read those.
    const uint32_t limit = 1024 * 1024;
    const auto data = randomData(limit + 8192);
    network.m_server->m_socket->write(data.data(), static_cast<uint32_t>(data.size()));
    CHECK_SOON(client.m_socket->getSize() > limit);

    CHECK(network.waitUntil([&] { return client.m_received.size() >= data.size(); }));
    CHECK(client.m_received == data);
  }
}

TEST(close_afterSending_otherSideGetsEverything)
{
  for (const auto &[caseName, level] : s_levels) {
    const test::Case named(caseName);
    setTrust(Settings::tlsTrustedServersDb(), Trust::Peer);
    setTrust(Settings::tlsTrustedClientsDb(), Trust::Peer);

    Network network(level);
    network.listen();
    auto &client = network.connect(level);
    CHECK(network.waitUntil([&] {
      return client.m_ready && network.m_server != nullptr && network.m_server->m_ready;
    }));

    // as the server that tells why it refuses a client
    const auto last = randomData(100'000);
    auto &socket = *network.m_server->m_socket;
    socket.write(last.data(), static_cast<uint32_t>(last.size()));
    socket.flush();
    socket.close();

    CHECK(network.waitUntil([&] { return client.m_closed; }));
    CHECK(client.m_received == last);
  }
}

TEST(listen_secondClient_connectsToo)
{
  for (const auto &[caseName, level] : s_levels) {
    const test::Case named(caseName);
    setTrust(Settings::tlsTrustedServersDb(), Trust::Peer);
    setTrust(Settings::tlsTrustedClientsDb(), Trust::Peer);

    Network network(level);
    network.listen();
    network.connect(level);
    CHECK(network.waitUntil([&] { return network.m_server != nullptr && network.m_server->m_ready; }));
    const auto *first = network.m_server;

    network.connect(level);

    CHECK(network.waitUntil([&] { return network.m_server != first && network.m_server->m_ready; }));
  }
}

TEST(listen_afterCallerHungUp_acceptsTheNext)
{
  for (const auto &[caseName, level] : s_levels) {
    const test::Case named(caseName);
    setTrust(Settings::tlsTrustedServersDb(), Trust::Peer);
    setTrust(Settings::tlsTrustedClientsDb(), Trust::Peer);

    Network network(level);
    network.listen();
    const int caller = network.connectRaw();
    CHECK(caller != -1);
    test::wait(std::chrono::milliseconds(50)); // the server knows, but did not accept yet
    const linger reset{1, 0};
    CHECK_EQUAL(::setsockopt(caller, SOL_SOCKET, SO_LINGER, &reset, sizeof(reset)), 0);
    ::close(caller);
    test::wait(std::chrono::milliseconds(50));

    auto &client = network.connect(level);

    CHECK(network.waitUntil([&] {
      return client.m_ready && network.m_server != nullptr && network.m_server->m_ready;
    }));
  }
}

// The server sends a client away with a message, and waits until it is sent. The
// mouse and keyboard hang meanwhile, so not for as long as that client likes.
TEST(flush_otherSideTakesNothing_givesUp)
{
  Network network(SecurityLevel::PlainText);
  network.listen();
  const int caller = network.connectRaw(); // never reads
  CHECK(caller != -1);
  CHECK(network.waitUntil([&] { return network.m_server != nullptr; }));
  auto &socket = *network.m_server->m_socket;
  const auto data = randomData(20'000'000);
  socket.write(data.data(), static_cast<uint32_t>(data.size()));

  std::atomic<bool> flushed = false;
  std::thread flush([&] {
    socket.flush();
    flushed = true;
  });
  const bool gaveUp = test::waitFor([&] { return flushed.load(); });
  ::close(caller); // ends the wait otherwise
  flush.join();

  CHECK(gaveUp);
}

TEST(connect_nobodyListens_fails)
{
  for (const auto &[caseName, level] : s_levels) {
    const test::Case named(caseName);
    Network network(level);
    auto &client = network.connect(level);

    CHECK(network.waitUntil([&] { return client.m_closed; }));
    CHECK(!client.m_ready);
  }
}

TEST(tls_serverNotTrusted_clientHangsUp)
{
  for (const auto &[caseName, trust] : s_distrust) {
    const test::Case named(caseName);
    setTrust(Settings::tlsTrustedServersDb(), trust);
    setTrust(Settings::tlsTrustedClientsDb(), Trust::Peer);

    Network network(SecurityLevel::PeerAuth);
    network.listen();
    auto &client = network.connect(SecurityLevel::PeerAuth);

    CHECK(network.waitUntil([&] { return client.m_closed; }));
    CHECK(!client.m_ready);
  }
}

TEST(tls_clientNotTrusted_serverRefuses)
{
  for (const auto &[caseName, trust] : s_distrust) {
    const test::Case named(caseName);
    setTrust(Settings::tlsTrustedServersDb(), Trust::Peer);
    setTrust(Settings::tlsTrustedClientsDb(), trust);

    Network network(SecurityLevel::PeerAuth);
    network.listen();
    network.connect(SecurityLevel::PeerAuth);

    CHECK(network.waitUntil([&] { return network.m_server != nullptr && network.m_server->m_refused; }));
    CHECK(!network.m_server->m_ready);
  }
}

TEST(tls_clientWithoutTls_isRefusedAndNextOneConnects)
{
  setTrust(Settings::tlsTrustedServersDb(), Trust::Peer);
  setTrust(Settings::tlsTrustedClientsDb(), Trust::Peer);

  Network network(SecurityLevel::PeerAuth);
  network.listen();
  auto &stranger = network.connect(SecurityLevel::PlainText);
  CHECK(network.waitUntil([&] { return stranger.m_ready; }));
  const std::string message = "not a TLS handshake";
  stranger.m_socket->write(message.data(), static_cast<uint32_t>(message.size()));
  CHECK(network.waitUntil([&] { return network.m_server != nullptr && network.m_server->m_refused; }));
  CHECK(!network.m_server->m_ready);

  auto &client = network.connect(SecurityLevel::PeerAuth);
  CHECK(network.waitUntil([&] { return client.m_ready && network.m_server->m_ready; }));
}
