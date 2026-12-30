/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2012 - 2016, 2026 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

// Client: connecting to the server, and losing it

#include "client/core/Client.h"

#include "arch/Arch.h"
#include "base/Log.h"
#include "client/proxy/ServerProxy.h"
#include "client/proxy/ServerProxy1_10.h"
#include "client/proxy/ServerProxy1_7.h"
#include "client/proxy/ServerProxy1_8.h"
#include "client/proxy/ServerProxy1_9.h"
#include "common/NetworkProtocol.h"
#include "common/Settings.h"
#include "deskflow/Computer.h"
#include "deskflow/PacketStreamFilter.h"
#include "deskflow/ProtocolTypes.h"
#include "deskflow/ProtocolUtil.h"
#include "deskflow/ipc/CoreIpc.h"
#include "net/IDataSocket.h"
#include "net/ISocketFactory.h"

#include <QMetaEnum>

void Client::setServerAddress(const NetworkAddress &address)
{
  m_serverAddress = address;
}

void Client::connect(size_t addressIndex)
{
  if (m_stream != nullptr) {
    return;
  }
  if (m_suspended) {
    m_connectOnResume = true;
    return;
  }

  auto securityLevel = m_useSecureNetwork ? SecurityLevel::PeerAuth : SecurityLevel::PlainText;

  try {
    // resolve the server hostname.  do this every time we connect
    // in case we couldn't resolve the address earlier or the address
    // has changed (which can happen frequently if this is a laptop
    // being shuttled between various networks).  patch by Brent
    // Priddy.
    m_resolvedAddressesCount = m_serverAddress.resolve(addressIndex);

    // m_serverAddress will be null if the hostname address is not reolved
    if (m_serverAddress.getAddress() != nullptr) {
      // to help users troubleshoot, show server host name (issue: 60)
      LOG_DEBUG(
          "connecting to '%s': %s:%i", m_serverAddress.getHostname().c_str(),
          ARCH->addrToString(m_serverAddress.getAddress()).c_str(), m_serverAddress.getPort()
      );
      ipcSendConnectionState(deskflow::core::ConnectionState::Connecting);
    }

    // create the socket
    IDataSocket *socket = m_socketFactory->create(ARCH->getAddrFamily(m_serverAddress.getAddress()), securityLevel);
    bindNetworkInterface(socket);

    // filter socket messages, including a packetizing filter
    m_stream = new PacketStreamFilter(m_events, socket, true);

    // connect
    LOG_VERBOSE("connecting to server");
    setupConnecting();
    setupTimer();
    socket->connect(m_serverAddress);
  } catch (BaseException &e) {
    cleanupTimer();
    cleanupConnecting();
    cleanupStream();
    LOG_VERBOSE("connection failed");
    sendConnectionFailedEvent(e.what());
    return;
  }
}

void Client::disconnect(const char *msg)
{
  cleanup();

  if (msg) {
    sendConnectionFailedEvent(msg);
  } else {
    sendEvent(EventTypes::ClientDisconnected);
  }
}

void Client::refuseConnection(deskflow::core::ConnectionRefusal reason, const char *msg)
{
  const auto metaEnum = QMetaEnum::fromType<deskflow::core::ConnectionRefusal>();
  ipcSendToClient("connectionRefused", metaEnum.valueToKey(static_cast<int>(reason)));

  cleanup();

  if (msg) {
    auto info = new FailInfo(msg);
    info->m_retry = true;
    Event event(EventTypes::ClientConnectionRefused, getEventTarget(), info, Event::EventFlags::DontFreeData);
    m_events->addEvent(std::move(event));
  }
}

void Client::handshakeComplete()
{
  m_ready = true;
  m_computer->enable();
  setupScreenLock();
  if (m_relativeMouseMoves && !m_hasRelativeRestorePosition) {
    saveRelativeRestorePosition();
  }
  sendEvent(EventTypes::ClientConnected);
}

bool Client::isConnected() const
{
  return (m_server != nullptr);
}

bool Client::isConnecting() const
{
  return (m_timer != nullptr);
}

NetworkAddress Client::getServerAddress() const
{
  return m_serverAddress;
}

void Client::sendConnectionFailedEvent(const char *msg)
{
  auto *info = new FailInfo(msg);
  info->m_retry = true;
  Event event(EventTypes::ClientConnectionFailed, getEventTarget(), info, Event::EventFlags::DontFreeData);
  m_events->addEvent(std::move(event));
}

void Client::setupConnecting()
{
  assert(m_stream != nullptr);

  if (Settings::value(Settings::Security::TlsEnabled).toBool()) {
    m_events->addHandler(EventTypes::DataSocketSecureConnected, m_stream->getEventTarget(), [this](const auto &) {
      handleConnected();
    });
  } else {
    m_events->addHandler(EventTypes::DataSocketConnected, m_stream->getEventTarget(), [this](const auto &) {
      handleConnected();
    });
  }
  m_events->addHandler(EventTypes::DataSocketConnectionFailed, m_stream->getEventTarget(), [this](const auto &e) {
    handleConnectionFailed(e);
  });
}

void Client::setupConnection()
{
  assert(m_stream != nullptr);

  m_events->addHandler(EventTypes::ClientDisconnectRequested, m_stream->getEventTarget(), [this](const auto &e) {
    handleDisconnectRequested(e);
  });
  m_events->addHandler(EventTypes::SocketDisconnected, m_stream->getEventTarget(), [this](const auto &) {
    handleDisconnected();
  });
  m_events->addHandler(EventTypes::StreamInputReady, m_stream->getEventTarget(), [this](const auto &) {
    handleHello();
  });
  m_events->addHandler(EventTypes::StreamOutputError, m_stream->getEventTarget(), [this](const auto &) {
    handleOutputError();
  });
  m_events->addHandler(EventTypes::StreamInputShutdown, m_stream->getEventTarget(), [this](const auto &) {
    handleDisconnected();
  });
  m_events->addHandler(EventTypes::StreamOutputShutdown, m_stream->getEventTarget(), [this](const auto &) {
    handleDisconnected();
  });
}

bool Client::setupComputer(int16_t protocolMinor)
{
  assert(m_server == nullptr);

  m_ready = false;

  // only 1.6 and later have a proxy: the clipboard, mouse wheel and key message formats
  // differ below that, and nothing older (synergy 1.4 and earlier) still needs supporting.
  // a version with no case is refused by the hello handler.
  switch (protocolMinor) {
  case 6:
    m_server = new ServerProxy(this, m_stream, m_events);
    break;
  case 7:
    m_server = new ServerProxy1_7(this, m_stream, m_events);
    break;
  case 8:
    m_server = new ServerProxy1_8(this, m_stream, m_events);
    break;
  case 9:
    m_server = new ServerProxy1_9(this, m_stream, m_events);
    break;
  case 13:
    m_server = new ServerProxy1_10(this, m_stream, m_events, true, true);
    break;
  case 12:
  case 11:
    m_server = new ServerProxy1_10(this, m_stream, m_events, true);
    break;
  case 10:
    m_server = new ServerProxy1_10(this, m_stream, m_events);
    break;
  default:
    break;
  }

  if (m_server != nullptr) {
    m_events->addHandler(EventTypes::ComputerShapeChanged, getEventTarget(), [this](const auto &) {
      handleShapeChanged();
    });
    m_events->addHandler(EventTypes::ClipboardGrabbed, getEventTarget(), [this](const auto &e) {
      handleClipboardGrabbed(e);
    });
    m_fileDragReceiver = std::make_unique<deskflow::filedrag::FileDragReceiver>(m_events, m_computer);
  }
  return m_server != nullptr;
}

void Client::setupTimer()
{
  assert(m_timer == nullptr);
  m_timer = m_events->newOneShotTimer(2.0, nullptr);
  m_events->addHandler(EventTypes::Timer, m_timer, [this](const auto &) { handleConnectTimeout(); });
}

void Client::cleanup()
{
  m_connectOnResume = false;
  cleanupTimer();
  cleanupComputer();
  cleanupConnecting();
  cleanupConnection();
}

void Client::cleanupConnecting()
{
  if (m_stream != nullptr) {
    m_events->removeHandler(EventTypes::DataSocketConnected, m_stream->getEventTarget());
    m_events->removeHandler(EventTypes::DataSocketSecureConnected, m_stream->getEventTarget());
    m_events->removeHandler(EventTypes::DataSocketConnectionFailed, m_stream->getEventTarget());
  }
}

void Client::cleanupConnection()
{
  if (m_stream != nullptr) {
    using enum EventTypes;
    m_events->removeHandler(StreamInputReady, m_stream->getEventTarget());
    m_events->removeHandler(StreamOutputError, m_stream->getEventTarget());
    m_events->removeHandler(StreamInputShutdown, m_stream->getEventTarget());
    m_events->removeHandler(StreamOutputShutdown, m_stream->getEventTarget());
    m_events->removeHandler(SocketDisconnected, m_stream->getEventTarget());
    m_events->removeHandler(ClientDisconnectRequested, m_stream->getEventTarget());
    cleanupStream();
  }
}

void Client::cleanupComputer()
{
  if (m_server != nullptr) {
    if (m_ready) {
      m_computer->disable();
      m_ready = false;
    }
    m_events->removeHandler(EventTypes::ComputerShapeChanged, getEventTarget());
    m_events->removeHandler(EventTypes::ClipboardGrabbed, getEventTarget());
    cleanupScreenLock();
    m_fileDragOutPaths.clear();
    m_fileDragReturning = false;
    m_fileDragReceiver.reset();
    m_leftButtonDown = false;
    m_fileDragReported = false;
    delete m_server;
    m_server = nullptr;
  }
}

void Client::cleanupTimer()
{
  if (m_timer != nullptr) {
    m_events->removeHandler(EventTypes::Timer, m_timer);
    m_events->deleteTimer(m_timer);
    m_timer = nullptr;
  }
}

void Client::cleanupStream()
{
  delete m_stream;
  m_stream = nullptr;
}

void Client::handleConnected()
{
  LOG_VERBOSE("connected, waiting for hello");
  cleanupConnecting();
  setupConnection();

  // reset clipboard state
  for (ClipboardID id = 0; id < kClipboardEnd; ++id) {
    m_ownClipboard[id] = false;
    m_sentClipboard[id] = false;
    m_timeClipboard[id] = 0;
  }
}

void Client::handleConnectionFailed(const Event &event)
{
  auto *info = static_cast<IDataSocket::ConnectionFailedInfo *>(event.getData());

  cleanupTimer();
  cleanupConnecting();
  cleanupStream();
  LOG_VERBOSE("connection failed");
  sendConnectionFailedEvent(info->m_what.c_str());
  delete info;
}

void Client::handleConnectTimeout()
{
  cleanupTimer();
  cleanupConnecting();
  cleanupConnection();
  cleanupStream();
  LOG_VERBOSE("connection timed out");
  sendConnectionFailedEvent("Timed out");
}

void Client::handleOutputError()
{
  cleanupTimer();
  cleanupComputer();
  cleanupConnection();
  LOG_WARN("error sending to server");
  sendEvent(EventTypes::ClientDisconnected);
}

void Client::handleDisconnected()
{
  cleanupTimer();
  cleanupComputer();
  cleanupConnection();
  LOG_VERBOSE("disconnected");
  sendEvent(EventTypes::ClientDisconnected);
}

void Client::handleDisconnectRequested(const Event &event)
{
  const auto *request = static_cast<const DisconnectRequest *>(event.getDataObject());
  if (request == nullptr) {
    disconnect(nullptr);
    return;
  }

  if (request->kind() == DisconnectRequest::Kind::Refuse) {
    refuseConnection(request->refusalReason(), request->message());
  } else {
    disconnect(request->message());
  }
}

void Client::handleHello()
{
  int16_t serverMajor;
  int16_t serverMinor;

  // as luck would have it, both "Synergy" and "Barrier" are 7 chars,
  // so we eat 7 chars and then test for either protocol name.
  // we cannot re-use `readf` to check for various hello messages,
  // as `readf` eats bytes (advances the stream position reference).
  std::string protocolName;
  ProtocolUtil::readf(m_stream, kMsgHello, &protocolName, &serverMajor, &serverMinor);

  if (const auto proto = networkProtocolFromString(QString::fromStdString(protocolName));
      proto == NetworkProtocol::Unknown) {
    LOG_WARN("hello back received with protocol: '%s'", protocolName.c_str());
    sendConnectionFailedEvent("got invalid hello message from server");
    cleanupTimer();
    cleanupConnection();
    return;
  }

  if (serverMajor != kProtocolMajorVersion) {
    LOG_WARN("server protocol version not compatible: %d.%d", serverMajor, serverMinor);
    sendConnectionFailedEvent(IncompatibleClientException(serverMajor, serverMinor).what());
    cleanupTimer();
    cleanupConnection();
    return;
  }

  int16_t helloBackMinor = kProtocolMinorVersion;
  if (serverMinor < kProtocolMinorVersion) {
    helloBackMinor = serverMinor;
    LOG_INFO(
        "downgrading client protocol version from %d.%d to %d.%d", //
        kProtocolMajorVersion, kProtocolMinorVersion, kProtocolMajorVersion, helloBackMinor
    );
  }

  // no proxy speaks the negotiated version, so hang up as incompatible rather than
  // talk a version the client does not implement, the same rule the server applies
  // when it picks a client proxy
  if (!setupComputer(helloBackMinor)) {
    LOG_WARN("server protocol version not supported: %d.%d", serverMajor, serverMinor);
    sendConnectionFailedEvent(IncompatibleClientException(serverMajor, serverMinor).what());
    cleanupTimer();
    cleanupConnection();
    return;
  }

  LOG_DEBUG("saying hello back with version %s %d.%d", protocolName.c_str(), kProtocolMajorVersion, helloBackMinor);

  // dynamically build write format for hello back since `ProtocolUtil::writef`
  // doesn't support formatting fixed length strings yet.
  std::string helloBackMessage = protocolName + kMsgHelloBackArgs;
  ProtocolUtil::writef(m_stream, helloBackMessage.c_str(), kProtocolMajorVersion, helloBackMinor, &m_name);

  // now connected but waiting to complete handshake
  cleanupTimer();

  // make sure we process any remaining messages later.  we won't
  // receive another event for already pending messages so we fake
  // one.
  if (m_stream->isReady()) {
    m_events->addEvent(Event(EventTypes::StreamInputReady, m_stream->getEventTarget()));
  }
}

void Client::handleSuspend()
{
  if (!m_suspended) {
    LOG_INFO("suspend");
    m_suspended = true;
    bool wasConnected = isConnected();
    disconnect(nullptr);
    m_connectOnResume = wasConnected;
  }
}

void Client::handleResume()
{
  if (m_suspended) {
    LOG_INFO("resume");
    m_suspended = false;
    if (m_connectOnResume) {
      m_connectOnResume = false;
      connect();
    }
  }
}

void Client::bindNetworkInterface(IDataSocket *socket) const
{
  const auto address = Settings::value(Settings::Core::Interface).toString();
  if (address.isEmpty())
    return;

  LOG_DEBUG("bind to network interface: %s", qPrintable(address));

  NetworkAddress bindAddress(address.toStdString());
  bindAddress.resolve();

  socket->bind(bindAddress);
}
