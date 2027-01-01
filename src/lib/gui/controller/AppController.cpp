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

#include "AppController.h"

#include "common/Settings.h"
#include "common/VersionInfo.h"
#include "gui/ActualControlDiscovery.h"
#include "gui/ActualControlPanel.h"
#include "gui/ActualControlRemoteControl.h"
#include "gui/TlsUtility.h"
#include "gui/core/ConnectionStatus.h"
#include "net/Fingerprint.h"

#include <QLocalServer>

using namespace deskflow::gui;

AppController::AppController()
    : m_coreProcess(m_serverConfig),
      m_status{new ConnectionStatus(this)},
      m_panel{new ActualControlPanel(this)},
      m_guiDupeChecker{new QLocalServer(this)},
      m_advertiser{new actualcontrol::discovery::Advertiser(this)},
      m_browser{new actualcontrol::discovery::Browser(this)},
      m_remoteListener{new actualcontrol::remote::Listener(this)},
      m_remoteSender{new actualcontrol::remote::Sender(this)}
{
  qDebug().noquote() << "active settings path:" << Settings::settingsPath();
  Settings::setValue(Settings::Core::LastVersion, kVersion);

  // In case of a previous crash remove first
  const auto guiSocketName = QStringLiteral("%1-gui").arg(kAppId);
  QLocalServer::removeServer(guiSocketName);
  m_guiDupeChecker->listen(guiSocketName);
  connect(m_guiDupeChecker, &QLocalServer::newConnection, m_panel, &ActualControlPanel::show);

  connect(Settings::instance(), &Settings::serverSettingsChanged, this, [this] { m_serverConfig.commit(); });

  // the core. queued: the state may change in the middle of a call to it
  connect(&m_coreProcess, &CoreProcess::error, this, &AppController::coreProcessError);
  connect(
      &m_coreProcess, &CoreProcess::processStateChanged, this, &AppController::coreProcessStateChanged,
      Qt::QueuedConnection
  );
  connect(&m_coreProcess, &CoreProcess::connectionStateChanged, this, &AppController::coreConnectionStateChanged);
  connect(&m_coreProcess, &CoreProcess::connectedClientsChanged, this, &AppController::serverClientsChanged);
  connect(&m_coreProcess, &CoreProcess::unrecognisedClient, this, &AppController::handleUnrecognisedClient);
  connect(&m_coreProcess, &CoreProcess::retryIn, m_status, &ConnectionStatus::setRetryDelay);
  connect(&m_coreProcess, &CoreProcess::peerFingerprint, this, &AppController::handlePeerFingerprint);
  connect(&m_coreProcess, &CoreProcess::missingKeyboardLayouts, this, &AppController::handleMissingKeyboardLayouts);
  // a client tries again every few seconds while it can't connect
  connect(&m_coreProcess, &CoreProcess::clientConnecting, this, [this] { showClientConnecting(5000); });
  m_clientConnectingTimer.setSingleShot(true);
  connect(&m_clientConnectingTimer, &QTimer::timeout, this, &AppController::clientConnectingEnded);

  // the panel, with its own menu bar icon
  connect(m_status, &ConnectionStatus::changed, this, &AppController::updatePanel);
  connect(m_panel, &ActualControlPanel::actionRequested, this, &AppController::handlePanelAction);
  m_panel->installStatusItem();
  // the server unlocks a locked client after Touch ID in that icon
  connect(&m_coreProcess, &CoreProcess::touchIdRequested, m_panel, &ActualControlPanel::beginTouchId);
  connect(&m_coreProcess, &CoreProcess::touchIdCancelled, m_panel, &ActualControlPanel::cancelTouchId);
  connect(m_panel, &ActualControlPanel::touchIdFinished, &m_coreProcess, &CoreProcess::sendTouchIdResult);
  connect(m_panel, &ActualControlPanel::touchIdNotShown, &m_coreProcess, &CoreProcess::sendTouchIdNotShown);

  // the other Macs
  connect(m_browser, &actualcontrol::discovery::Browser::serversChanged, this, &AppController::foundServersChanged);
  connect(
      m_remoteListener, &actualcontrol::remote::Listener::connectRequested, this, &AppController::handleConnectRequest
  );
  connect(m_remoteSender, &actualcontrol::remote::Sender::asked, this, &AppController::connectClientAsked);
  connect(m_remoteSender, &actualcontrol::remote::Sender::recognised, this, &AppController::connectClientRecognised);
  connect(m_remoteSender, &actualcontrol::remote::Sender::finished, this, &AppController::connectClientFinished);
  connect(m_panel, &ActualControlPanel::codeCancelled, this, [this] {
    if (m_codeRequest)
      m_codeRequest->reply(false, tr("It was refused there"));
  });
  m_advertisingRetryTimer.setSingleShot(true);
  m_advertisingRetryTimer.setInterval(kAdvertisingRetryTime);
  connect(&m_advertisingRetryTimer, &QTimer::timeout, this, &AppController::updateAdvertising);

  if (TlsUtility::isEnabled()) {
    if (constexpr int kMinKeySize = 2048; Settings::value(Settings::Security::KeySize).toInt() < kMinKeySize) {
      qInfo("the key of the certificate is too small, making a new one");
      Settings::setValue(Settings::Security::KeySize, kMinKeySize);
    }
    if (!TlsUtility::isCertValid())
      TlsUtility::generateCertificate();
  }

  m_coreProcess.setAddress(serverAddress());
  setMode(Settings::value(Settings::Core::CoreMode).value<CoreMode>());
}

AppController::~AppController()
{
  m_guiDupeChecker->close();
  m_coreProcess.cleanup();

  // its requests hide their code from the panel, so they go before it
  delete m_remoteListener;
}
