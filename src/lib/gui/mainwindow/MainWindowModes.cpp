/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2024 - 2026 Chris Rizzitello <sithord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2012 - 2024 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

// MainWindow: being the server or a client, and of which server

#include "MainWindow.h"
#include "ui_MainWindow.h"

#include "dialogs/ClientConfigDialog.h"
#include "dialogs/serverconfig/ServerConfigDialog.h"

#include "common/Settings.h"
#include "common/VersionInfo.h"
#include "gui/ActualControlDiscovery.h"
#include "gui/ActualControlRemoteControl.h"
#include "gui/widgets/ActualControlIcons.h"
#include "net/FingerprintDatabase.h"
#include "widgets/StatusBar.h"

#include <QComboBox>
#include <QMessageBox>
#include <QPointer>
#include <QSignalBlocker>
#include <QStandardItemModel>
#include <QTimer>

#include <algorithm>

using namespace deskflow::gui;

void MainWindow::coreModeToggled(bool checked)
{
  // this method is called when rbClient or rbServer toggles
  // with both being in the same group one must be turned on if the other is turned off
  // only react to toggle on to avoid calling everything twice when the user switches modes
  if (!checked)
    return;

  Settings::CoreMode mode = Settings::CoreMode::None;

  if (ui->rbModeServer->isChecked())
    mode = Settings::CoreMode::Server;
  if (ui->rbModeClient->isChecked())
    mode = Settings::CoreMode::Client;

  qDebug() << QStringLiteral("change mode to: %1").arg(QVariant::fromValue(mode).toString());

  if (m_coreProcess.isStarted() && m_coreProcess.mode() != mode)
    m_coreProcess.stop();
  m_coreProcess.setMode(mode);

  Settings::setValue(Settings::Core::CoreMode, mode);
  if (mode == Settings::CoreMode::Server && !Settings::value(Settings::Server::ExternalConfig).toBool() &&
      m_serverConfig.ensureServer()) {
    qInfo("placing this computer in the arrangement");
    m_serverConfig.commit();
  }
  Settings::save();

  updateModeControls();
  updatePanel();
}

void MainWindow::updateModeControls()
{
  const auto mode = m_coreProcess.mode();
  const bool isServer = mode == Settings::CoreMode::Server;
  const bool isClient = mode == Settings::CoreMode::Client;

  ui->serverOptions->setVisible(isServer);
  ui->clientOptions->setVisible(isClient);
  ui->lblNoMode->setVisible(!isServer && !isClient);
  toggleCanRunCore(canRunCore());

  ui->lblIpAddresses->setVisible(
      (isClient && !Settings::value(Settings::Core::Interface).toString().isEmpty()) || isServer
  );

  if (ui->lblIpAddresses->isVisible())
    updateNetworkInfo();

  if (isServer) {
    m_networkMonitor->startMonitoring();
  } else {
    m_networkMonitor->stopMonitoring();
  }

  // a client lists the servers to connect to; a server lists the other
  // servers, to set them as its clients
  if (isClient || isServer)
    m_browser->start();
  else
    m_browser->stop();
  updateAdvertising();

  updatePanel();

  // no start/stop button: the core starts on its own (see startCoreIfReady)
  ui->btnToggleCore->setVisible(false);
  if (isServer || isClient)
    startCoreIfReady();

  if (isServer || isClient)
    updateModeControlLabels();
}

void MainWindow::updateModeControlLabels()
{
  const bool isServer = m_coreProcess.mode() == CoreMode::Server;
  const bool isStarted = m_coreProcess.isStarted();

  QString startText;
  QString stopText;
  QIcon startIcon;
  QIcon stopIcon;

  if (isServer) {
    startText = tr("Start");
    stopText = tr("Stop");
    startIcon = QIcon::fromTheme(QStringLiteral("system-run"));
    stopIcon = QIcon::fromTheme(QIcon::ThemeIcon::ProcessStop);
  } else {
    startText = tr("Connect");
    stopText = tr("Disconnect");
    startIcon = QIcon::fromTheme(QStringLiteral("network-connect"));
    stopIcon = QIcon::fromTheme(QStringLiteral("network-disconnect"));
  }

  m_actionStartCore->setText(startText);
  m_actionStartCore->setIcon(startIcon);
  m_actionStopCore->setText(stopText);
  m_actionStopCore->setIcon(stopIcon);

  if (isStarted) {
    ui->btnToggleCore->setText(stopText);
    ui->btnToggleCore->setIcon(stopIcon);
  } else {
    ui->btnToggleCore->setText(startText);
    ui->btnToggleCore->setIcon(startIcon);
  }
}

void MainWindow::serverConnectionConfigureClient(const QString &clientName)
{
  m_serverConfigDialogVisible = true;
  ServerConfigDialog dialog(this, m_serverConfig);
  if (dialog.addClient(clientName) && dialog.exec() == QDialog::Accepted) {
    m_coreProcess.restart();
  }
  m_serverConfigDialogVisible = false;
}

void MainWindow::showConfigureServer(const QString &message)
{
  ServerConfigDialog dialog(this, serverConfig());
  dialog.message(message);
  if ((dialog.exec() == QDialog::Accepted) && m_coreProcess.isStarted()) {
    m_coreProcess.restart();
  }
}

void MainWindow::showConfigureClient()
{
  ClientConfigDialog dialog(this);
  if ((dialog.exec() == QDialog::Accepted) && m_coreProcess.isStarted()) {
    m_coreProcess.restart();
  }
}

void MainWindow::updateConfigureButtons()
{
  // icon-only gear buttons (the text comes back on retranslate)
  const auto icon = actualcontrol::icons::gear(palette().color(QPalette::ButtonText));
  for (auto *button : {ui->btnConfigureServer, ui->btnConfigureClient}) {
    button->setIcon(icon);
    button->setIconSize(QSize(18, 18));
    button->setText(QString());
    button->setFixedSize(32, 32);
  }
  ui->btnConfigureServer->setToolTip(tr("Configure server"));
  ui->btnConfigureClient->setToolTip(tr("Configure client"));
}

void MainWindow::updateAdvertising()
{
  // a server, for clients to find it; a client, for a server to ask it to
  // connect ("Connect" in the server's panel)
  const bool started = m_coreProcess.processState() == ProcessState::Started;
  const bool serving = started && m_coreProcess.mode() == CoreMode::Server;
  const bool asClient = started && m_coreProcess.mode() == CoreMode::Client;
  if (!serving && !asClient) {
    m_advertiser->stop();
    m_remoteListener->stop();
    return;
  }
  if (!m_advertiser->isActive() || m_advertiser->isClient() != asClient) {
    const auto name = Settings::value(Settings::Core::ComputerName).toString();
    const auto port = static_cast<quint16>(Settings::value(Settings::Core::Port).toInt());
    // other computers can ask this server to become their client
    if (!m_remoteListener->isListening() && generateCertificate())
      m_remoteListener->start(
          actualcontrol::remote::controlPort(port), Settings::value(Settings::Security::Certificate).toString()
      );
    m_advertiser->start(name, port, m_remoteListener->port(), asClient);
  }
}

void MainWindow::updateServerPicker()
{
  enum Kind
  {
    Found,
    Current,
    Placeholder,
    Manual
  };
  constexpr int kKindRole = Qt::UserRole;
  constexpr int kAddressRole = Qt::UserRole + 1;

  const auto current = ui->lineHostname->text().trimmed();
  const auto ownName = Settings::value(Settings::Core::ComputerName).toString();

  QSignalBlocker blocker(m_serverPicker);
  m_serverPicker->clear();
  int selected = -1;
  QString serverName;

  for (const auto &server : m_browser->servers()) {
    if (server.isClient || server.name.compare(ownName, Qt::CaseInsensitive) == 0)
      continue;
    m_serverPicker->addItem(server.name);
    const int row = m_serverPicker->count() - 1;
    m_serverPicker->setItemData(row, Found, kKindRole);
    m_serverPicker->setItemData(row, server.address(), kAddressRole);
    auto details = server.host;
    if (!server.addresses.isEmpty())
      details += QStringLiteral(" (%1)").arg(server.addresses.join(QStringLiteral(", ")));
    m_serverPicker->setItemData(row, details, Qt::ToolTipRole);
    if (selected < 0 && server.matches(current)) {
      selected = row;
      serverName = server.name;
    }
  }
  const bool foundAny = m_serverPicker->count() > 0;

  // keep showing the configured server while it is not found on the network
  if (selected < 0 && !current.isEmpty() && !m_manualHostEntry) {
    m_serverPicker->insertItem(0, current);
    m_serverPicker->setItemData(0, Current, kKindRole);
    m_serverPicker->setItemData(0, current, kAddressRole);
    m_serverPicker->setItemData(0, tr("Not found on the network right now"), Qt::ToolTipRole);
    selected = 0;
  }

  if (!foundAny) {
    m_serverPicker->addItem(tr("Searching for Macs…"));
    const int row = m_serverPicker->count() - 1;
    m_serverPicker->setItemData(row, Placeholder, kKindRole);
    if (auto *model = qobject_cast<QStandardItemModel *>(m_serverPicker->model()))
      model->item(row)->setEnabled(false);
    if (selected < 0 && !m_manualHostEntry)
      selected = row;
  }

  m_serverPicker->insertSeparator(m_serverPicker->count());
  m_serverPicker->addItem(tr("Enter address…"));
  const int manualRow = m_serverPicker->count() - 1;
  m_serverPicker->setItemData(manualRow, Manual, kKindRole);
  if (m_manualHostEntry)
    selected = manualRow;

  m_serverPicker->setCurrentIndex(selected);
  ui->lineHostname->setVisible(m_manualHostEntry);
  m_statusBar->setServerName(serverName);
  updatePanel();
}

void MainWindow::serverPicked(int index)
{
  constexpr int kKindRole = Qt::UserRole;
  constexpr int kAddressRole = Qt::UserRole + 1;
  enum Kind
  {
    Found,
    Current,
    Placeholder,
    Manual
  };

  const auto kind = m_serverPicker->itemData(index, kKindRole).toInt();
  if (kind == Manual) {
    m_manualHostEntry = true;
    ui->lineHostname->setVisible(true);
    ui->lineHostname->setFocus();
    ui->lineHostname->selectAll();
    return;
  }
  if (kind != Found)
    return;

  m_manualHostEntry = false;
  connectToServer(m_serverPicker->itemData(index, kAddressRole).toString());
}

void MainWindow::connectToServer(const QString &address)
{
  const bool changed = address != ui->lineHostname->text().trimmed();
  if (changed)
    ui->lineHostname->setText(address); // saves it and updates the core's address
  updateServerPicker();

  // picking a server connects to it
  if (m_coreProcess.processState() == ProcessState::Stopped)
    startCore();
  else if (changed)
    m_coreProcess.restart();
}

void MainWindow::setAsClient(const QString &address)
{
  if (m_remoteSender->isBusy())
    return;

  const auto servers = m_browser->servers();
  const auto found = std::find_if(servers.cbegin(), servers.cend(), [&](const auto &server) {
    return server.address() == address;
  });
  m_setAsClientAddress = address;
  m_setAsClientError.clear();
  if (found == servers.cend() || found->controlPort == 0) {
    setAsClientFinished(false, tr("This Mac's Actual Control can't be set as client: update it first"));
    return;
  }
  if (!generateCertificate()) {
    setAsClientFinished(false, tr("This Mac has no certificate"));
    return;
  }
  m_setAsClientName = found->name;
  updatePanel();

  // the other Mac connects here by name, so a new address doesn't matter
  const auto port = static_cast<quint16>(Settings::value(Settings::Core::Port).toInt());
  auto server = actualcontrol::remote::localHostName();
  if (constexpr quint16 kDefaultPort = 24800; port != kDefaultPort)
    server += QStringLiteral(":%1").arg(port);
  const auto host = found->addresses.isEmpty() ? found->host : found->addresses.first();
  m_remoteSender->sendBecomeClient(
      host, found->controlPort, Settings::value(Settings::Core::ComputerName).toString(), server,
      Settings::value(Settings::Security::Certificate).toString()
  );
}

void MainWindow::setAsClientFinished(bool ok, const QString &error)
{
  if (!ok) {
    m_setAsClientError = error.isEmpty() ? tr("It refused") : error;
    updatePanel();
    // the error goes after a while, unless another try replaced it
    const auto address = m_setAsClientAddress;
    QTimer::singleShot(10000, this, [this, address] {
      if (m_remoteSender->isBusy() || m_setAsClientAddress != address)
        return;
      m_setAsClientAddress.clear();
      m_setAsClientError.clear();
      updatePanel();
    });
    return;
  }

  qInfo().noquote() << m_setAsClientName << "becomes a client of this Mac";
  // it still advertises as a server until it has switched, then connects
  expectModeChange(m_setAsClientName, kSetAsClientConnectTime, false);
  m_setAsClientAddress.clear();
  m_setAsClientError.clear();

  // asked from here: trust it as a client, so it doesn't have to be accepted
  if (const auto fingerprint = m_remoteSender->peerFingerprint(); fingerprint.isValid()) {
    FingerprintDatabase db;
    db.read(Settings::tlsTrustedClientsDb());
    if (!db.isTrusted(fingerprint)) {
      db.addTrusted(fingerprint);
      if (!db.write(Settings::tlsTrustedClientsDb()))
        qWarning().noquote() << "unable to write fingerprint to db:" << Settings::tlsTrustedClientsDb();
    }
  }

  // this Mac shares its keyboard and mouse with it now; it connects once
  // its server has stopped
  m_expectingClient = true;
  if (m_coreProcess.mode() != CoreMode::Server)
    ui->rbModeServer->setChecked(true);
  else if (m_coreProcess.isStarted())
    showClientConnecting(kSetAsClientConnectTime);
  updatePanel();
}

void MainWindow::handleBecomeClientRequest(actualcontrol::remote::Request *request)
{
  QPointer<actualcontrol::remote::Request> guard(request);
  const auto ownName = Settings::value(Settings::Core::ComputerName).toString();
  const auto name = request->name().isEmpty() ? request->server() : request->name();
  const auto fingerprint = request->fingerprint();

  // a server this Mac already trusts may take it; another one is asked for
  FingerprintDatabase db;
  db.read(Settings::tlsTrustedServersDb());
  if (!db.isTrusted(fingerprint)) {
    QMessageBox box(this);
    box.setIcon(QMessageBox::Question);
    box.setWindowTitle(kAppName);
    box.setText(tr("Use the keyboard and mouse of %1?").arg(name));
    box.setInformativeText(tr("%1 asks this Mac to become its client.").arg(name));
    auto *allow = box.addButton(tr("Allow"), QMessageBox::AcceptRole);
    box.setDefaultButton(allow);
    box.setEscapeButton(box.addButton(tr("Refuse"), QMessageBox::RejectRole));
#ifdef Q_OS_MACOS
    forceAppActive();
#endif
    box.raise();
    box.activateWindow();
    box.exec();
    if (!guard)
      return; // the other Mac gave up meanwhile
    if (box.clickedButton() != allow) {
      qInfo().noquote() << "refused to become a client of" << name;
      request->reply(false, tr("Refused on %1").arg(ownName));
      return;
    }
    db.addTrusted(fingerprint);
    if (!db.write(Settings::tlsTrustedServersDb())) {
      qCritical().noquote() << "unable to write fingerprint to db:" << Settings::tlsTrustedServersDb();
      request->reply(false, tr("%1 could not save the trust").arg(ownName));
      return;
    }
  }

  const auto server = request->server();
  request->reply(true);
  // after the answer has gone: becoming a client stops this server
  QTimer::singleShot(0, this, [this, server] { becomeClientOf(server); });
}

void MainWindow::becomeClientOf(const QString &server)
{
  qInfo().noquote() << "becoming a client of" << server;
  m_manualHostEntry = false;
  if (m_coreProcess.mode() == CoreMode::Client) {
    connectToServer(server);
    return;
  }
  // the client starts with this address once the server has stopped
  ui->lineHostname->setText(server);
  ui->rbModeClient->setChecked(true);
}

void MainWindow::expectModeChange(const QString &name, int ms, bool untilServer)
{
  if (name.isEmpty())
    return;
  m_modeChanges.insert(name, {QDeadlineTimer(ms), untilServer});
  // the spinner goes when it is due, if nothing ended it before
  QTimer::singleShot(ms + 50, this, &MainWindow::updatePanel);
  updatePanel();
}
