/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2015 - 2016 Synergy App Ltd
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Actual Control modifications: 2026-12-30 by A. Ichou; see NOTICE.md.
 */

#include "SecureListenSocket.h"

#include "arch/Arch.h"
#include "arch/ArchException.h"
#include "common/Settings.h"
#include "net/SocketMultiplexer.h"
#include "net/tls/SecureSocket.h"

//
// SecureListenSocket
//

SecureListenSocket::SecureListenSocket(
    IEventQueue *events, SocketMultiplexer *socketMultiplexer, IArchNetwork::AddressFamily family,
    SecurityLevel securityLevel
)
    : TCPListenSocket(events, socketMultiplexer, family),
      m_securityLevel{securityLevel}

{
  // do nothing
}

std::unique_ptr<IDataSocket> SecureListenSocket::newDataSocket(ArchSocket accepted)
{
  auto secureSocket = std::make_unique<SecureSocket>(events(), socketMultiplexer(), accepted, m_securityLevel);
  secureSocket->initSsl(true);

  // default location of the TLS cert file in users dir
  if (!secureSocket->loadCertificate(Settings::value(Settings::Security::Certificate).toString())) {
    return nullptr;
  }

  secureSocket->secureAccept();

  return secureSocket;
}
