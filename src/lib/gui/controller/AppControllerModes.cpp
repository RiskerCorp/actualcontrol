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

// AppController: server or client, and connecting to other computers

#include "AppController.h"

#include "common/Settings.h"
#include "gui/ActualControlDiscovery.h"
#include "gui/ActualControlPanel.h"
#include "gui/ActualControlRemoteControl.h"
#include "gui/TlsUtility.h"
#include "gui/core/ConnectionStatus.h"
#include "net/FingerprintDatabase.h"
#include "platform/OSXScreenUnlock.h"

#include <algorithm>
#include <utility>

using namespace deskflow::gui;

void AppController::setMode(CoreMode mode)
{
  qDebug() << QStringLiteral("change mode to: %1").arg(QVariant::fromValue(mode).toString());

  if (m_coreProcess.isStarted() && m_coreProcess.mode() != mode)
    m_coreProcess.stop();
  m_coreProcess.setMode(mode);

  Settings::setValue(Settings::Core::CoreMode, mode);
  if (mode == CoreMode::Server && !Settings::value(Settings::Server::ExternalConfig).toBool() &&
      m_serverConfig.ensureServer()) {
    qInfo("placing this computer in the arrangement");
    m_serverConfig.commit();
  }
  Settings::save();

  if (mode != CoreMode::Server)
    cancelConnectClient();

  // the panel lists the servers to use, and on a server the computers to ask
  m_browser->start();
  updateAdvertising();
  updatePanel();
  if (mode != CoreMode::None)
    startCoreIfReady();
}

void AppController::updateAdvertising()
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
      ensureCertificate())
    m_remoteListener->start(controlPort, Settings::value(Settings::Security::Certificate).toString());
  // another program may have the port, such as Orbit: until it is free, a
  // server can't ask this computer anything
  if (m_remoteListener->port() != controlPort)
    m_advertisingRetryTimer.start();

  const bool isServer = m_coreProcess.mode() == CoreMode::Server;
  if (isServer && m_coreProcess.processState() != ProcessState::Started)
    m_advertiser->stop();
  else
    m_advertiser->start(name, port, m_remoteListener->port(), !isServer);
}

QString AppController::serverAddress() const
{
  return Settings::value(Settings::Client::RemoteHost).toString().trimmed();
}

void AppController::setServerAddress(const QString &address)
{
  m_coreProcess.setAddress(address);
  Settings::setValue(Settings::Client::RemoteHost, address);
  foundServersChanged();
}

QString AppController::foundServerName() const
{
  const auto address = serverAddress();
  const auto ownName = Settings::value(Settings::Core::ComputerName).toString();
  for (const auto &server : m_browser->servers()) {
    if (!server.isClient && server.name.compare(ownName, Qt::CaseInsensitive) != 0 && server.matches(address))
      return server.name;
  }
  return {};
}

void AppController::foundServersChanged()
{
  m_status->setServerName(foundServerName());
  updatePanel();
}

void AppController::connectToServer(const QString &address)
{
  const bool changed = address != serverAddress();
  if (changed)
    setServerAddress(address);

  // picking a server connects to it
  if (m_coreProcess.processState() == ProcessState::Stopped)
    m_coreProcess.start();
  else if (changed)
    m_coreProcess.restart();
}

void AppController::useServer(const QString &address)
{
  if (address.isEmpty())
    return;
  if (m_coreProcess.mode() == CoreMode::Client) {
    connectToServer(address);
    return;
  }
  // the client starts with this address once the server has stopped
  setServerAddress(address);
  setMode(CoreMode::Client);
}

void AppController::connectClient(const QString &address)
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
  if (!ensureCertificate()) {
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

void AppController::connectClientAsked(actualcontrol::remote::Ask ask, const QString &server, int wrongCodes)
{
  m_connectClientAsk = ask;
  m_connectClientServer = server;
  m_connectClientWrongCodes = wrongCodes;
  updatePanel();
}

void AppController::answerConnectClient(const QString &code)
{
  using actualcontrol::remote::Ask;
  const auto ask = std::exchange(m_connectClientAsk, Ask::Nothing);
  if (ask == Ask::Code)
    m_remoteSender->sendCode(code);
  else if (ask != Ask::Nothing)
    m_remoteSender->confirm();
  updatePanel();
}

void AppController::cancelConnectClient()
{
  if (!m_remoteSender->isBusy())
    return;
  m_remoteSender->cancel();
  m_connectClientAddress.clear();
  m_connectClientAsk = {};
  updatePanel();
}

void AppController::connectClientFinished(bool ok, const QString &error)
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

void AppController::connectClientRecognised(const Fingerprint &fingerprint)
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

void AppController::handleConnectRequest(actualcontrol::remote::Request *request)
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

void AppController::continueConnectRequest(actualcontrol::remote::Request *request)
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
    // nothing of ours shows over the lock screen
    if (deskflow::screenunlock::osx::isScreenLocked()) {
      request->reply(false, tr("Unlock it first: it has to show a code"));
      return;
    }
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

QString AppController::otherServerInUse(const actualcontrol::remote::Request *request) const
{
  const auto host = serverAddress();
  if (m_coreProcess.mode() != CoreMode::Client || host.compare(request->server(), Qt::CaseInsensitive) == 0 ||
      m_status->phase() != ConnectionStatus::Phase::Connected)
    return {};
  const auto servers = m_browser->servers();
  const auto found = std::find_if(servers.cbegin(), servers.cend(), [&](const auto &server) {
    return !server.isClient && server.matches(host);
  });
  if (found == servers.cend())
    return host;
  return found->name.compare(request->name(), Qt::CaseInsensitive) == 0 ? QString() : found->name;
}

void AppController::expectModeChange(const QString &name, int ms, bool untilServer)
{
  if (name.isEmpty())
    return;
  m_modeChanges.insert(name, {QDeadlineTimer(ms), untilServer});
  // the spinner goes when it is due, if nothing ended it before
  QTimer::singleShot(ms + 50, this, &AppController::updatePanel);
  updatePanel();
}
