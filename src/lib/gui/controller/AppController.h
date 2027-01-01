/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2024 - 2026 Chris Rizzitello <sithord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2012 - 2024 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 * Actual Control modifications: 2026-12-31 by A. Ichou; see NOTICE.md.
 */

#pragma once

#include "gui/config/ServerConfig.h"
#include "gui/core/CoreProcess.h"

#include <QDeadlineTimer>
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QTimer>

struct Fingerprint;
class ActualControlPanel;
class ConnectionStatus;
class QLocalServer;
namespace actualcontrol::discovery {
class Advertiser;
class Browser;
} // namespace actualcontrol::discovery
namespace actualcontrol::remote {
enum class Ask;
class Listener;
class Request;
class Sender;
} // namespace actualcontrol::remote

//! Runs the core process, finds the other Macs and serves the menu bar panel,
//! which holds the whole interface
class AppController : public QObject
{
  using ConnectionState = deskflow::core::ConnectionState;
  using CoreMode = Settings::CoreMode;
  using CoreProcess = deskflow::gui::CoreProcess;
  using ProcessState = deskflow::core::ProcessState;

  Q_OBJECT

public:
  AppController();
  ~AppController() override;

private:
  // the core process
  void coreProcessError(CoreProcess::Error error);
  void coreConnectionStateChanged();
  void coreProcessStateChanged(ProcessState state);
  void updateStatus();
  void restartCore();
  void startCoreIfReady();
  void tryAutoStart();
  bool canRunCore() const;
  void serverClientsChanged(const QStringList &clients);
  void handleMissingKeyboardLayouts(const QString &layouts);
  //! Server: shows that a computer is connecting, for at least @p ms
  void showClientConnecting(int ms);
  void clientConnectingEnded();

  // the panel
  void updatePanel();
  void sendPanelState();
  void handlePanelAction(const QString &name, const QJsonObject &arguments);

  // server or client, and the other Macs
  void setMode(CoreMode mode);
  void updateAdvertising();
  //! Client: the address of the server to use; empty before the first choice
  QString serverAddress() const;
  void setServerAddress(const QString &address);
  //! Name of the server found at serverAddress(); empty when it is not found
  QString foundServerName() const;
  void foundServersChanged();
  void connectToServer(const QString &address);
  //! Uses the keyboard and mouse of the server at @p address, whatever this
  //! computer did before
  void useServer(const QString &address);
  //! Server: asks the computer at @p address (found with Bonjour) to connect here
  void connectClient(const QString &address);
  //! It asks something back, shown in the panel
  void connectClientAsked(actualcontrol::remote::Ask ask, const QString &server, int wrongCodes);
  //! The user's answer, sent to it
  void answerConnectClient(const QString &code);
  void cancelConnectClient();
  void connectClientFinished(bool ok, const QString &error);
  //! It proved that it shows the code the user typed
  void connectClientRecognised(const Fingerprint &fingerprint);
  //! A server asks this Mac to connect to it
  void handleConnectRequest(actualcontrol::remote::Request *request);
  //! Asks what is still to be settled, or connects
  void continueConnectRequest(actualcontrol::remote::Request *request);
  //! Name of the server this client is connected to; empty if it is not, or
  //! if it is the one that sent @p request
  QString otherServerInUse(const actualcontrol::remote::Request *request) const;
  void expectModeChange(const QString &name, int ms, bool untilServer);

  // trust
  void handleUnrecognisedClient(const QString &clientName);
  void handlePeerFingerprint(const QString &fingerprint);
  //! Asks whether to trust a computer connecting for the first time
  bool askToTrustPeer(bool isClient, const QString &peerName);
  //! Path of the file with the trusted clients or servers
  QString trustedFingerprintDatabase() const;
  //! Makes this computer's certificate if it has none
  bool ensureCertificate();

  ServerConfig m_serverConfig;
  CoreProcess m_coreProcess;
  ConnectionStatus *m_status = nullptr;
  ActualControlPanel *m_panel = nullptr;
  QLocalServer *m_guiDupeChecker = nullptr; // a second start shows the panel of this one
  bool m_startWhenStopped = false;          // start the core once the previous one has stopped
  bool m_panelUpdatePending = false;
  // why the screen unlock password was not stored, shown in the panel
  QString m_screenUnlockError;

  // fingerprints asked about already
  QStringList m_checkedClients;
  QStringList m_checkedServers;

  // Bonjour: a server advertises itself, a client lists the servers it finds
  actualcontrol::discovery::Advertiser *m_advertiser = nullptr;
  actualcontrol::discovery::Browser *m_browser = nullptr;
  // "Connect" on a server sends a request to connect; every computer takes it
  actualcontrol::remote::Listener *m_remoteListener = nullptr;
  actualcontrol::remote::Sender *m_remoteSender = nullptr;
  QTimer m_advertisingRetryTimer; // while the listener has no port
  static constexpr int kAdvertisingRetryTime = 10000;
  QString m_connectClientAddress; // the found computer asked, while waiting or failed
  QString m_connectClientError;
  QString m_connectClientName;
  // what it asks back, until the user answers here
  actualcontrol::remote::Ask m_connectClientAsk{};
  QString m_connectClientServer;
  int m_connectClientWrongCodes = 0;
  // the request whose code is on this computer's screen
  QPointer<actualcontrol::remote::Request> m_codeRequest;
  // server: a computer is connecting, until it is connected or this times out
  QTimer m_clientConnectingTimer;
  static constexpr int kClientConnectTime = 30000;

  QStringList m_connectedClients;
  // Computers between two modes, by name: the panel shows a spinner instead
  // of a button that would be stale ("Connect" on a Mac becoming a server)
  struct ModeChange
  {
    QDeadlineTimer deadline;
    bool untilServer = false; // also ends once it advertises as a server
  };
  QHash<QString, ModeChange> m_modeChanges;
  static constexpr int kClientLeftChangeTime = 10000;
};
