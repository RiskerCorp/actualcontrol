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

// AppController: certificates, and which computers to trust

#include "AppController.h"

#include "common/Settings.h"
#include "gui/Alert.h"
#include "gui/TlsUtility.h"
#include "net/FingerprintDatabase.h"

#include <QFile>

using namespace deskflow::gui;

void AppController::handleUnrecognisedClient(const QString &clientName)
{
  if (Settings::value(Settings::Server::ExternalConfig).toBool())
    return;

  if (m_serverConfig.isFull() || m_serverConfig.computerExists(clientName))
    return;

  // a new computer appears in the arrangement as soon as it connects: add it
  // next to the server, then reload the server's config so it is accepted
  // when it tries again (the other clients stay connected)
  qInfo().noquote() << "adding new client" << clientName << "next to the server";
  m_serverConfig.addClient(clientName);
  Settings::setValue(Settings::Computer::Name.arg(clientName), clientName);
  m_serverConfig.commit();
  Settings::save();
  updatePanel();
  m_coreProcess.reloadConfig();
}

void AppController::handlePeerFingerprint(const QString &fingerprint)
{
  // "<fingerprint> <computer name>"; peers with an older certificate send
  // no name
  const auto separator = fingerprint.indexOf(' ');
  const auto sha256Text = QString(fingerprint.left(separator)).remove(':');
  const auto peerName = separator < 0 ? QString() : fingerprint.mid(separator + 1).trimmed();
  const Fingerprint sha256 = {QCryptographicHash::Sha256, QByteArray::fromHex(sha256Text.toLatin1())};

  const bool isClient = m_coreProcess.mode() == CoreMode::Client;
  if ((isClient && m_checkedServers.contains(sha256Text)) || (!isClient && m_checkedClients.contains(sha256Text))) {
    qDebug("ignoring fingerprint, already handled");
    return;
  }

  FingerprintDatabase db;
  db.read(trustedFingerprintDatabase());

  if (db.isTrusted(sha256)) {
    qDebug("fingerprint is trusted");
    return;
  }

  if (isClient) {
    m_checkedServers.append(sha256Text);
    m_coreProcess.stop();
  } else {
    m_checkedClients.append(sha256Text);
  }

  if (!askToTrustPeer(isClient, peerName)) {
    qInfo().noquote() << (isClient ? "connection to server refused:" : "client refused:")
                      << (peerName.isEmpty() ? sha256Text : peerName);
    return;
  }

  db.addTrusted(sha256);
  if (!db.write(trustedFingerprintDatabase())) {
    qCritical().noquote() << "unable to write fingerprint to db:" << trustedFingerprintDatabase();
    m_coreProcess.stop();
    return;
  }
  if (isClient) {
    m_checkedServers.removeAll(sha256Text);
    m_coreProcess.start();
  } else {
    m_checkedClients.removeAll(sha256Text);
  }
}

bool AppController::askToTrustPeer(bool isClient, const QString &peerName)
{
  // a server is known by the name it was picked by when its certificate
  // carries none
  auto name = peerName;
  if (name.isEmpty() && isClient)
    name = foundServerName();
  if (name.isEmpty() && isClient)
    name = serverAddress();

  actualcontrol::Alert alert;
  if (isClient) {
    alert.title = (name.isEmpty() ? tr("Connect to this server?") : tr("Connect to %1?").arg(name)).toStdString();
    alert.buttons = {tr("Yes").toStdString(), tr("No").toStdString()};
  } else {
    alert.title = (name.isEmpty() ? tr("A computer is trying to connect") : tr("%1 is trying to connect").arg(name))
                      .toStdString();
    alert.buttons = {tr("Accept").toStdString(), tr("Refuse").toStdString()};
  }
  return actualcontrol::showAlert(alert).button == 0;
}

QString AppController::trustedFingerprintDatabase() const
{
  const bool isClient = m_coreProcess.mode() == CoreMode::Client;
  return isClient ? Settings::tlsTrustedServersDb() : Settings::tlsTrustedClientsDb();
}

bool AppController::ensureCertificate()
{
  return QFile::exists(Settings::value(Settings::Security::Certificate).toString()) ||
         TlsUtility::generateCertificate();
}
