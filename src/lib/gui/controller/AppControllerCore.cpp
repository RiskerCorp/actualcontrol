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

// AppController: starting, stopping and following the core process

#include "AppController.h"

#include "common/Settings.h"
#include "gui/ActualControlPanel.h"
#include "gui/Alert.h"
#include "gui/core/ConnectionStatus.h"

using namespace deskflow::gui;

void AppController::coreProcessError(CoreProcess::Error error)
{
  if (error == CoreProcess::Error::AddressMissing) {
    m_panel->show(); // to choose a server there
  } else if (error == CoreProcess::Error::StartFailed) {
    auto message = tr("The Core executable could not be started.\n"
                      "Please check if you have sufficient permissions to run %1.")
                       .arg(kCoreBinName);

    if (m_coreProcess.mode() == CoreMode::Server) {
      const auto mode = Settings::value(Settings::Server::ExternalConfig).toBool() ? tr("read") : tr("read and write");
      message.append(tr("\nAdditionally, check you are able to %1 the server config file: %2")
                         .arg(mode, Settings::serverConfigFile()));
    }
    actualcontrol::showAlert({.title = kAppName, .text = message.toStdString()});
  }
}

void AppController::restartCore()
{
  if (m_coreProcess.processState() == ProcessState::Stopped)
    m_coreProcess.start();
  else
    m_coreProcess.restart();
}

void AppController::handleMissingKeyboardLayouts(const QString &layouts)
{
  if (Settings::value(Settings::Gui::IgnoreMissingKeyboardLayouts).toBool())
    return;

  const auto answer = actualcontrol::showAlert({
      .title = tr("Missing Keyboard Layouts").toStdString(),
      .text = tr("Keyboard layout support requires matching layouts on all computers. "
                 "The following layouts from the other computer are not installed on this computer:\n\n%1\n\n"
                 "Please install them to enable support for these layouts.")
                  .arg(layouts)
                  .toStdString(),
      .checkbox = tr("Don't show this again").toStdString(),
  });
  if (answer.isChecked)
    Settings::setValue(Settings::Gui::IgnoreMissingKeyboardLayouts, true);
}

void AppController::updateStatus()
{
  const auto process = m_coreProcess.processState();
  const bool isServer = m_coreProcess.mode() == CoreMode::Server;
  m_status->setStatus(m_coreProcess.connectionState(), process, isServer);
  if (isServer && process == ProcessState::Started && m_clientConnectingTimer.isActive())
    m_status->showServerConnecting();
}

void AppController::coreProcessStateChanged(ProcessState state)
{
  using enum ProcessState;
  updateStatus();
  updateAdvertising();
  // a server that stops doesn't say that its clients are gone
  if (state == Stopped || state == RetryPending)
    serverClientsChanged({});
  updatePanel();
  if (state == Stopped)
    tryAutoStart();
}

void AppController::coreConnectionStateChanged()
{
  qDebug() << "core connection state changed:" << m_coreProcess.connectionState();
  updateStatus();
}

void AppController::serverClientsChanged(const QStringList &clients)
{
  // one more client: the one that was connecting is connected
  if (clients.size() > m_connectedClients.size())
    m_clientConnectingTimer.stop();
  // a client that left may be switching to server mode: its Bonjour entry
  // still says client for a moment
  for (const auto &name : std::as_const(m_connectedClients)) {
    if (!clients.contains(name))
      expectModeChange(name, kClientLeftChangeTime, true);
  }
  m_connectedClients = clients;
  updatePanel();
  if (m_coreProcess.mode() != CoreMode::Server || !m_coreProcess.isStarted())
    return;
  if (m_clientConnectingTimer.isActive())
    m_status->showServerConnecting();
  else
    m_status->setServerClients(clients);
}

void AppController::showClientConnecting(int ms)
{
  if (m_coreProcess.mode() != CoreMode::Server || !m_coreProcess.isStarted())
    return;
  if (!m_clientConnectingTimer.isActive() || m_clientConnectingTimer.remainingTime() < ms)
    m_clientConnectingTimer.start(ms);
  m_status->showServerConnecting();
}

void AppController::clientConnectingEnded()
{
  if (m_coreProcess.mode() != CoreMode::Server || !m_coreProcess.isStarted())
    return;
  m_status->setServerClients(m_connectedClients);
}

void AppController::startCoreIfReady()
{
  // there is no start button: the server starts when its mode is chosen, a
  // client as soon as it has a server
  m_startWhenStopped = true;
  QTimer::singleShot(0, this, &AppController::tryAutoStart);
}

void AppController::tryAutoStart()
{
  if (!m_startWhenStopped)
    return;
  const auto state = m_coreProcess.processState();
  if (!canRunCore() || state != ProcessState::Stopping)
    m_startWhenStopped = false; // only wait while the previous core stops
  if (canRunCore() && state == ProcessState::Stopped)
    m_coreProcess.start();
}

bool AppController::canRunCore() const
{
  const auto mode = m_coreProcess.mode();
  return mode == CoreMode::Server || (mode == CoreMode::Client && !serverAddress().isEmpty());
}
