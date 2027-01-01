/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include "common/Enums.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>

//! The state of the connection as the panel shows it: a phase and a text
class ConnectionStatus : public QObject
{
  Q_OBJECT

public:
  enum class Phase
  {
    Idle,       //!< not running or disconnected
    Waiting,    //!< a server without clients
    Connecting, //!< a client looking for its server, or a server with a client coming
    Connected
  };

  explicit ConnectionStatus(QObject *parent = nullptr);

  Phase phase() const
  {
    return m_phase;
  }
  QString text() const
  {
    return m_text;
  }

  void setStatus(deskflow::core::ConnectionState connection, deskflow::core::ProcessState process, bool isServer);
  void setServerClients(const QStringList &clients);
  //! Server: a computer is connecting
  void showServerConnecting();
  //! Client: the name of the server, shown once connected
  void setServerName(const QString &name);
  //! Client: seconds until it tries again
  void setRetryDelay(int seconds);

Q_SIGNALS:
  void changed();

private:
  void show(Phase phase, const QString &text);
  void showConnectedToServer();
  void showConnecting();

  Phase m_phase = Phase::Idle;
  QString m_text;
  QString m_serverName;
  bool m_isConnectedAsClient = false;
  int m_retryDelay = -1;
  QTimer m_retryTimer;
};
