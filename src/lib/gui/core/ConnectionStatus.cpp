/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#include "ConnectionStatus.h"

#include "common/Constants.h"
#include "common/Settings.h"

using deskflow::core::ConnectionState;
using deskflow::core::ProcessState;

ConnectionStatus::ConnectionStatus(QObject *parent) : QObject(parent), m_text(tr("%1 is not running").arg(kAppName))
{
  m_retryTimer.setInterval(1000);
  connect(&m_retryTimer, &QTimer::timeout, this, &ConnectionStatus::showConnecting);
}

void ConnectionStatus::show(Phase phase, const QString &text)
{
  if (phase == m_phase && text == m_text)
    return;
  m_phase = phase;
  m_text = text;
  Q_EMIT changed();
}

void ConnectionStatus::setStatus(ConnectionState connection, ProcessState process, bool isServer)
{
  m_retryTimer.stop();
  m_isConnectedAsClient = false;
  const bool isRunning = process == ProcessState::Started;
  if (!isRunning || connection == ConnectionState::Connected || connection == ConnectionState::Disconnected)
    m_retryDelay = -1;

  switch (process) {
    using enum ProcessState;
  case Starting:
    show(Phase::Idle, tr("%1 is starting...").arg(kAppName));
    return;
  case RetryPending:
    show(Phase::Idle, tr("%1 will retry in a moment...").arg(kAppName));
    return;
  case Stopping:
    show(Phase::Idle, tr("%1 is stopping...").arg(kAppName));
    return;
  case Stopped:
    show(Phase::Idle, tr("%1 is not running").arg(kAppName));
    return;
  case Started:
    break;
  }

  switch (connection) {
    using enum ConnectionState;
  case Listening:
    if (isServer)
      setServerClients({});
    else
      show(Phase::Idle, m_text);
    break;
  case Connecting:
    showConnecting();
    if (Settings::value(Settings::Client::DynamicConnectionRetry).toBool())
      m_retryTimer.start();
    break;
  case Connected:
    m_isConnectedAsClient = !isServer;
    if (isServer)
      show(Phase::Connected, m_text);
    else
      showConnectedToServer();
    break;
  case Disconnected:
    show(Phase::Idle, tr("%1 is disconnected").arg(kAppName));
    break;
  }
}

void ConnectionStatus::setServerClients(const QStringList &clients)
{
  if (clients.isEmpty()) {
    show(Phase::Waiting, tr("%1 is waiting for clients").arg(kAppName));
    return;
  }
  //: Shown when in server mode and at least 1 client is connected
  //: %1 is replaced by the app name
  //: %2 will be a list of at least one client
  show(Phase::Connected, tr("%1 is connected to %2").arg(kAppName, clients.join(QStringLiteral(", "))));
}

void ConnectionStatus::showServerConnecting()
{
  show(Phase::Connecting, tr("%1 is connecting...").arg(kAppName));
}

void ConnectionStatus::setServerName(const QString &name)
{
  m_serverName = name;
  if (m_isConnectedAsClient)
    showConnectedToServer();
}

void ConnectionStatus::showConnectedToServer()
{
  const auto name = m_serverName.isEmpty() ? Settings::value(Settings::Client::RemoteHost).toString() : m_serverName;
  //: Shown when in client mode and connected; %1 is the app name, %2 the server
  show(Phase::Connected, tr("%1 is connected to %2").arg(kAppName, name));
}

void ConnectionStatus::setRetryDelay(int seconds)
{
  m_retryDelay = seconds;
}

void ConnectionStatus::showConnecting()
{
  if (m_retryDelay < 2 || !Settings::value(Settings::Client::DynamicConnectionRetry).toBool()) {
    show(Phase::Connecting, tr("%1 is connecting...").arg(kAppName));
    return;
  }
  show(
      Phase::Connecting,
      tr("%1 is waiting %2 seconds before the next retry").arg(kAppName, QString::number(m_retryDelay))
  );
  m_retryDelay--;
}
