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

// MainWindow: being the server or a client, and of which server

#include "MainWindow.h"
#include "ui_MainWindow.h"

#include "dialogs/ClientConfigDialog.h"
#include "dialogs/serverconfig/ServerConfigDialog.h"

#include "common/Settings.h"
#include "common/VersionInfo.h"
#include "gui/ActualControlDiscovery.h"
#include "gui/ActualControlPanel.h"
#include "gui/ActualControlRemoteControl.h"
#include "gui/TlsUtility.h"
#include "gui/widgets/ActualControlIcons.h"
#include "net/FingerprintDatabase.h"
#include "widgets/StatusBar.h"

#include <QComboBox>
#include <QSignalBlocker>
#include <QStandardItemModel>
#include <QTimer>

#include <algorithm>
#include <utility>

#ifdef Q_OS_MACOS
#include "platform/OSXScreenUnlock.h"
#endif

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

  if (mode != Settings::CoreMode::Server)
    cancelConnectClient();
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

  // the panel lists the servers to use, and on a server the computers to ask
  m_browser->start();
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
  // a server, once it runs, for clients to find it; any other computer always,
  // for a server to ask it to connect ("Connect" in the server's panel): it may
  // have no keyboard and mouse to choose anything itself
  const auto name = Settings::value(Settings::Core::ComputerName).toString();
  const auto port = static_cast<quint16>(Settings::value(Settings::Core::Port).toInt());
  const auto controlPort = actualcontrol::remote::controlPort(port);
  // with the certificate the core uses: the other computer trusts that one
  if ((m_remoteListener->port() != controlPort ||
       m_remoteListener->certificateDigest() != TlsUtility::certFingerprint()) &&
      generateCertificate())
    m_remoteListener->start(controlPort, Settings::value(Settings::Security::Certificate).toString());
  // another program may have the port, such as Orbit: until it is free, a
  // server can't ask this computer anything
  if (m_remoteListener->port() != controlPort)
    m_advertisingRetryTimer->start();

  const bool isServer = m_coreProcess.mode() == CoreMode::Server;
  if (isServer && m_coreProcess.processState() != ProcessState::Started)
    m_advertiser->stop();
  else
    m_advertiser->start(name, port, m_remoteListener->port(), !isServer);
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

void MainWindow::useServer(const QString &address)
{
  m_manualHostEntry = false;
  if (m_coreProcess.mode() == CoreMode::Client) {
    connectToServer(address);
    return;
  }
  // the client starts with this address once the server has stopped
  ui->lineHostname->setText(address);
  ui->rbModeClient->setChecked(true);
}

void MainWindow::connectClient(const QString &address)
{
  if (m_remoteSender->isBusy() || m_coreProcess.mode() != CoreMode::Server)
    return;

  const auto servers = m_browser->servers();
  const auto found =
      std::find_if(servers.cbegin(), servers.cend(), [&](const auto &server) { return server.address() == address; });
  m_connectClientAddress = address;
  m_connectClientError.clear();
  m_connectClientAsk = {};
  if (found == servers.cend() || found->controlPort == 0) {
    connectClientFinished(false, tr("It can't be asked to connect right now"));
    return;
  }
  if (!generateCertificate()) {
    connectClientFinished(false, tr("This Mac has no certificate"));
    return;
  }
  m_connectClientName = found->name;
  updatePanel();

  // the other Mac connects here by name, so a new address doesn't matter
  const auto port = static_cast<quint16>(Settings::value(Settings::Core::Port).toInt());
  auto server = actualcontrol::remote::localHostName();
  if (constexpr quint16 kDefaultPort = 24800; port != kDefaultPort)
    server += QStringLiteral(":%1").arg(port);
  const auto host = found->addresses.isEmpty() ? found->host : found->addresses.first();
  m_remoteSender->sendConnect(
      host, found->controlPort, Settings::value(Settings::Core::ComputerName).toString(), server,
      Settings::value(Settings::Security::Certificate).toString()
  );
}

void MainWindow::connectClientAsked(actualcontrol::remote::Ask ask, const QString &server, int wrongCodes)
{
  m_connectClientAsk = ask;
  m_connectClientServer = server;
  m_connectClientWrongCodes = wrongCodes;
  updatePanel();
}

void MainWindow::answerConnectClient(const QString &code)
{
  using actualcontrol::remote::Ask;
  const auto ask = std::exchange(m_connectClientAsk, Ask::Nothing);
  if (ask == Ask::Code)
    m_remoteSender->sendCode(code);
  else if (ask != Ask::Nothing)
    m_remoteSender->confirm();
  updatePanel();
}

void MainWindow::cancelConnectClient()
{
  if (!m_remoteSender->isBusy())
    return;
  m_remoteSender->cancel();
  m_connectClientAddress.clear();
  m_connectClientAsk = {};
  updatePanel();
}

void MainWindow::connectClientFinished(bool ok, const QString &error)
{
  m_connectClientAsk = {};
  if (!ok) {
    m_connectClientError = error.isEmpty() ? tr("It refused") : error;
    updatePanel();
    // the error goes after a while, unless another try replaced it
    const auto address = m_connectClientAddress;
    QTimer::singleShot(10000, this, [this, address] {
      if (m_remoteSender->isBusy() || m_connectClientAddress != address)
        return;
      m_connectClientAddress.clear();
      m_connectClientError.clear();
      updatePanel();
    });
    return;
  }

  qInfo().noquote() << m_connectClientName << "connects to this Mac";
  // a spinner stands in for its button until it is connected
  expectModeChange(m_connectClientName, kClientConnectTime, false);
  m_connectClientAddress.clear();
  m_connectClientError.clear();
  showClientConnecting(kClientConnectTime);
  updatePanel();
}

void MainWindow::connectClientRecognised(const Fingerprint &fingerprint)
{
  // trust it as a client, so it doesn't have to be accepted
  FingerprintDatabase db;
  db.read(Settings::tlsTrustedClientsDb());
  if (db.isTrusted(fingerprint))
    return;
  db.addTrusted(fingerprint);
  if (!db.write(Settings::tlsTrustedClientsDb()))
    qWarning().noquote() << "unable to write fingerprint to db:" << Settings::tlsTrustedClientsDb();
}

void MainWindow::handleConnectRequest(actualcontrol::remote::Request *request)
{
  using actualcontrol::remote::Request;
  connect(request, &Request::codeAccepted, this, [this, request] {
    m_panel->hideCode();
    // the user saw this screen: this Mac knows the server from now on
    FingerprintDatabase db;
    db.read(Settings::tlsTrustedServersDb());
    db.addTrusted(request->fingerprint());
    if (!db.write(Settings::tlsTrustedServersDb())) {
      qCritical().noquote() << "unable to write fingerprint to db:" << Settings::tlsTrustedServersDb();
      request->reply(false, tr("It could not save the trust"));
      return;
    }
    continueConnectRequest(request);
  });
  connect(request, &Request::confirmed, this, [this, request] { continueConnectRequest(request); });
  // refused, cancelled on the other Mac, or it took too long
  connect(request, &QObject::destroyed, this, [this] {
    if (!m_codeRequest)
      m_panel->hideCode();
  });
  continueConnectRequest(request);
}

void MainWindow::continueConnectRequest(actualcontrol::remote::Request *request)
{
  using namespace actualcontrol::remote;
  const auto name = request->name().isEmpty() ? request->server() : request->name();
  const auto otherServer = otherServerInUse(request);

  FingerprintDatabase db;
  db.read(Settings::tlsTrustedServersDb());
  const auto ask = nextAsk({
      .isTrusted = db.isTrusted(request->fingerprint()),
      .sharesItsOwn = m_coreProcess.mode() == CoreMode::Server,
      .usesOtherServer = !otherServer.isEmpty(),
      .confirmed = request->confirmedAsk(),
  });

  if (ask == Ask::Code) {
#ifdef Q_OS_MACOS
    // nothing of ours shows over the lock screen
    if (deskflow::screenunlock::osx::isScreenLocked()) {
      request->reply(false, tr("Unlock it first: it has to show a code"));
      return;
    }
#endif
    if (const auto code = request->askCode(); !code.isEmpty()) {
      m_codeRequest = request;
      m_panel->showCode(code, name);
    }
    return;
  }
  if (ask != Ask::Nothing) {
    request->askToConfirm(ask, otherServer);
    return;
  }

  const auto server = request->server();
  request->reply(true);
  qInfo().noquote() << "connecting to" << server << "as asked by" << name;
  // the answer goes out first
  QTimer::singleShot(0, this, [this, server] { useServer(server); });
}

QString MainWindow::otherServerInUse(const actualcontrol::remote::Request *request) const
{
  const auto host = ui->lineHostname->text().trimmed();
  if (m_coreProcess.mode() != CoreMode::Client || host.compare(request->server(), Qt::CaseInsensitive) == 0 ||
      m_statusBar->statusIconState() != ActualControlStatusIcon::State::Connected)
    return {};
  const auto servers = m_browser->servers();
  const auto found = std::find_if(servers.cbegin(), servers.cend(), [&](const auto &server) {
    return !server.isClient && server.matches(host);
  });
  if (found == servers.cend())
    return host;
  return found->name.compare(request->name(), Qt::CaseInsensitive) == 0 ? QString() : found->name;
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
