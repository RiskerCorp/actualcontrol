/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2012 - 2016 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md.
 */

#include "net/TCPListenSocket.h"

#include "arch/Arch.h"
#include "arch/ArchException.h"
#include "base/IEventQueue.h"
#include "base/Log.h"
#include "common/ExitCodes.h"
#include "io/IOException.h"
#include "net/NetworkAddress.h"
#include "net/SocketException.h"
#include "net/SocketMultiplexer.h"
#include "net/TCPSocket.h"
#include "net/TSocketMultiplexerMethodJob.h"

//
// TCPListenSocket
//

TCPListenSocket::TCPListenSocket(
    IEventQueue *events, SocketMultiplexer *socketMultiplexer, IArchNetwork::AddressFamily family
)
    : m_events(events),
      m_socketMultiplexer(socketMultiplexer)
{
  try {
    m_socket = ARCH->newSocket(family, IArchNetwork::SocketType::Stream);
  } catch (ArchNetworkException &e) {
    throw SocketCreateException(e.what());
  }
}

TCPListenSocket::~TCPListenSocket()
{
  try {
    if (m_socket != nullptr) {
      m_socketMultiplexer->removeSocket(this);
      ARCH->closeSocket(m_socket);
    }
  } catch (...) {
    // ignore
    LOG_WARN("error while closing TCP socket");
  }
}

void TCPListenSocket::bind(const NetworkAddress &addr)
{
  LOG_DEBUG("binding to address: %s:%d", addr.getHostname().c_str(), addr.getPort());
  try {
    std::scoped_lock lock{m_mutex};

    // Reuse the address so the server can restart quickly: macOS holds the port in TIME_WAIT for a
    // few minutes after it closed.
    ARCH->setReuseAddrOnSocket(m_socket, true);

    ARCH->bindSocket(m_socket, addr.getAddress());
    ARCH->listenOnSocket(m_socket);
    m_socketMultiplexer->addSocket(
        this, new TSocketMultiplexerMethodJob<TCPListenSocket>(
                  this, &TCPListenSocket::serviceListening, m_socket, true, false
              )
    );
  } catch (ArchNetworkAddressInUseException &e) {
    throw SocketAddressInUseException(e.what());
  } catch (ArchNetworkException &e) {
    throw SocketBindException(e.what());
  }
}

void TCPListenSocket::close()
{
  std::scoped_lock lock{m_mutex};
  if (m_socket == nullptr) {
    throw IOClosedException();
  }
  try {
    m_socketMultiplexer->removeSocket(this);
    ARCH->closeSocket(m_socket);
    m_socket = nullptr;
  } catch (ArchNetworkException &e) {
    throw SocketIOCloseException(e.what());
  }
}

void *TCPListenSocket::getEventTarget() const
{
  return const_cast<void *>(static_cast<const void *>(this));
}

std::unique_ptr<IDataSocket> TCPListenSocket::accept()
{
  std::unique_ptr<IDataSocket> socket;
  try {
    // nullptr if the other side hung up before we answered
    if (const auto accepted = ARCH->acceptSocket(m_socket, nullptr); accepted != nullptr) {
      socket = newDataSocket(accepted);
    }
  } catch (const std::exception &e) {
    LOG_WARN("could not accept a connection: %s", e.what());
  }

  // also after a failure, or nobody could connect any more
  setListeningJob();
  return socket;
}

std::unique_ptr<IDataSocket> TCPListenSocket::newDataSocket(ArchSocket accepted)
{
  return std::make_unique<TCPSocket>(m_events, m_socketMultiplexer, accepted);
}

void TCPListenSocket::setListeningJob()
{
  m_socketMultiplexer->addSocket(
      this,
      new TSocketMultiplexerMethodJob<TCPListenSocket>(this, &TCPListenSocket::serviceListening, m_socket, true, false)
  );
}

ISocketMultiplexerJob *TCPListenSocket::serviceListening(ISocketMultiplexerJob *job, bool read, bool, bool error)
{
  if (error) {
    // not close(): that waits for the service thread, which is this one.
    // the owner closes the socket.
    LOG_ERR("the socket that listens for clients failed");
    // no client could connect any more: the app starts us again
    m_events->addEvent(Event(EventTypes::Quit, nullptr, new ExitEventData(s_exitFailed)));
    return nullptr;
  }
  if (read) {
    m_events->addEvent(Event(EventTypes::ListenSocketConnecting, this));
    // stop polling on this socket until the client accepts
    return nullptr;
  }
  return job;
}
