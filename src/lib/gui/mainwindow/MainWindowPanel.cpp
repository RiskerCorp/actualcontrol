/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2024 - 2026 Chris Rizzitello <sithord48@gmail.com>
 * SPDX-FileCopyrightText: (C) 2012 - 2024 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2008 Volker Lanz <vl@fidra.de>
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

// MainWindow: the menu bar panel

#include "MainWindow.h"
#include "ui_MainWindow.h"

#include "common/Settings.h"
#include "gui/OrbitDiscovery.h"
#include "gui/OrbitPanel.h"
#include "widgets/StatusBar.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QTimer>

#include <algorithm>

#if defined(Q_OS_MACOS)
#include "gui/OSXScreenUnlockPassword.h"

#endif

using namespace deskflow::gui;

void MainWindow::updatePanel()
{
  // coalesce: many changes come together
  if (m_panelUpdatePending || !m_panel)
    return;
  m_panelUpdatePending = true;
  QTimer::singleShot(0, this, &MainWindow::sendPanelState);
}

void MainWindow::sendPanelState()
{
  m_panelUpdatePending = false;
  using IconState = OrbitStatusIcon::State;

  QJsonObject state;
  const auto mode = m_coreProcess.mode();
  state[QStringLiteral("mode")] = mode == CoreMode::Server   ? QStringLiteral("server")
                                  : mode == CoreMode::Client ? QStringLiteral("client")
                                                             : QStringLiteral("none");
  switch (m_statusBar->statusIconState()) {
  case IconState::Idle:
    state[QStringLiteral("phase")] = QStringLiteral("idle");
    break;
  case IconState::Waiting:
    state[QStringLiteral("phase")] = QStringLiteral("waiting");
    break;
  case IconState::Connecting:
    state[QStringLiteral("phase")] = QStringLiteral("connecting");
    break;
  case IconState::Connected:
    state[QStringLiteral("phase")] = QStringLiteral("connected");
    break;
  }
  state[QStringLiteral("statusText")] = m_statusBar->statusText();
  state[QStringLiteral("animatedMenuBarIcon")] = Settings::value(Settings::Gui::AnimatedMenuBarIcon).toBool();

  state[QStringLiteral("server")] = QJsonObject{
      {QStringLiteral("trackpadGestures"), Settings::value(Settings::Server::TrackpadGestures).toBool()},
      {QStringLiteral("fileDragDrop"), Settings::value(Settings::Server::EnableFileDragDrop).toBool()},
      {QStringLiteral("clipboard"), Settings::value(Settings::Server::EnableClipboard).toBool()},
      {QStringLiteral("touchIdInMenuBar"), Settings::value(Settings::Server::TouchIdInMenuBar).toBool()},
  };
  const auto host = ui->lineHostname->text().trimmed();
  QJsonObject client{
      {QStringLiteral("invertHorizontalScroll"), Settings::value(Settings::Client::InvertXScroll).toBool()},
      {QStringLiteral("invertVerticalScroll"), Settings::value(Settings::Client::InvertYScroll).toBool()},
      {QStringLiteral("host"), host},
  };
#ifdef Q_OS_MACOS
  client[QStringLiteral("screenUnlock")] = screenunlock::hasPassword();
  if (!m_screenUnlockError.isEmpty())
    client[QStringLiteral("screenUnlockError")] = m_screenUnlockError;
#endif
  state[QStringLiteral("client")] = client;

  // end the mode changes that are over: connected here, advertised as a
  // server when that ends it, or too long
  const auto foundServers = m_browser->servers();
  for (auto it = m_modeChanges.begin(); it != m_modeChanges.end();) {
    const auto &name = it.key();
    const bool advertisedAsServer = std::any_of(foundServers.cbegin(), foundServers.cend(), [&](const auto &server) {
      return !server.isClient && server.name.compare(name, Qt::CaseInsensitive) == 0;
    });
    if (it->deadline.hasExpired() || m_connectedClients.contains(name) || (it->untilServer && advertisedAsServer))
      it = m_modeChanges.erase(it);
    else
      ++it;
  }

  const auto ownName = Settings::value(Settings::Core::ComputerName).toString();
  QJsonArray servers;
  for (const auto &server : foundServers) {
    if (server.name.compare(ownName, Qt::CaseInsensitive) == 0)
      continue;
    // a client lists servers only; a server lists the clients not connected
    // to it (to ask them to connect) and the other servers (to set as client)
    if (server.isClient && (mode != CoreMode::Server || m_connectedClients.contains(server.name)))
      continue;
    auto detail = server.host;
    if (!server.addresses.isEmpty())
      detail += QStringLiteral(" (%1)").arg(server.addresses.join(QStringLiteral(", ")));
    servers.append(QJsonObject{
        {QStringLiteral("name"), server.name},
        {QStringLiteral("address"), server.address()},
        {QStringLiteral("detail"), detail},
        {QStringLiteral("canSetAsClient"), server.controlPort != 0},
        {QStringLiteral("isClient"), server.isClient},
        {QStringLiteral("isChanging"), mode == CoreMode::Server && m_modeChanges.contains(server.name)},
    });
    if (!server.isClient && !state.contains(QStringLiteral("selectedServer")) && server.matches(host))
      state[QStringLiteral("selectedServer")] = server.address();
  }
  state[QStringLiteral("servers")] = servers;
  if (!m_setAsClientAddress.isEmpty()) {
    QJsonObject request{{QStringLiteral("address"), m_setAsClientAddress}};
    if (!m_setAsClientError.isEmpty())
      request[QStringLiteral("error")] = m_setAsClientError;
    state[QStringLiteral("setAsClient")] = request;
  }

  const int columns = Settings::value(Settings::Server::GridWidth).toInt();
  const int rows = Settings::value(Settings::Server::GridHeight).toInt();
  QJsonArray computers;
  const auto &list = std::as_const(m_serverConfig).computers();
  for (int i = 0; i < list.size(); ++i) {
    const auto &computer = list[i];
    if (computer.isNull())
      continue;
    const bool isServer = computer.name() == m_serverConfig.getServerName();
    computers.append(QJsonObject{
        {QStringLiteral("name"), computer.name()},
        {QStringLiteral("column"), i % columns},
        {QStringLiteral("row"), i / columns},
        {QStringLiteral("isServer"), isServer},
        {QStringLiteral("isConnected"), m_connectedClients.contains(computer.name())},
    });
  }
  state[QStringLiteral("arrangement")] = QJsonObject{
      {QStringLiteral("columns"), columns},
      {QStringLiteral("rows"), rows},
      {QStringLiteral("computers"), computers},
  };

  m_panel->setState(state);
}

void MainWindow::handlePanelAction(const QString &name, const QJsonObject &arguments)
{
  if (name == QStringLiteral("selectMode")) {
    const auto mode = arguments.value(QStringLiteral("mode")).toString();
    if (mode == QStringLiteral("server"))
      ui->rbModeServer->setChecked(true);
    else if (mode == QStringLiteral("client"))
      ui->rbModeClient->setChecked(true);
  } else if (name == QStringLiteral("setOption")) {
    static const QHash<QString, QString> keys = {
        {QStringLiteral("trackpadGestures"), Settings::Server::TrackpadGestures},
        {QStringLiteral("fileDragDrop"), Settings::Server::EnableFileDragDrop},
        {QStringLiteral("clipboard"), Settings::Server::EnableClipboard},
        {QStringLiteral("touchIdInMenuBar"), Settings::Server::TouchIdInMenuBar},
        {QStringLiteral("invertHorizontalScroll"), Settings::Client::InvertXScroll},
        {QStringLiteral("invertVerticalScroll"), Settings::Client::InvertYScroll},
    };
    const auto option = arguments.value(QStringLiteral("key")).toString();
    if (option == QStringLiteral("animatedMenuBarIcon")) {
      Settings::setValue(Settings::Gui::AnimatedMenuBarIcon, arguments.value(QStringLiteral("value")).toBool());
      Settings::save();
      updatePanel(); // the panel's menu bar icon follows this setting
      return;
    }
    const auto key = keys.value(option);
    if (key.isEmpty())
      return;
    Settings::setValue(key, arguments.value(QStringLiteral("value")).toBool());
    Settings::save();
    updatePanel();
    // the core takes its options again without disconnecting
    m_coreProcess.reloadConfig();
  } else if (name == QStringLiteral("pickServer")) {
    m_manualHostEntry = false;
    connectToServer(arguments.value(QStringLiteral("address")).toString().trimmed());
  } else if (name == QStringLiteral("setAsClient")) {
    setAsClient(arguments.value(QStringLiteral("address")).toString());
  } else if (name == QStringLiteral("moveComputer")) {
    const int columns = Settings::value(Settings::Server::GridWidth).toInt();
    const int rows = Settings::value(Settings::Server::GridHeight).toInt();
    const auto index = [&](const QString &column, const QString &row) {
      const int c = arguments.value(column).toInt(-1);
      const int r = arguments.value(row).toInt(-1);
      return (c < 0 || r < 0 || c >= columns || r >= rows) ? -1 : r * columns + c;
    };
    const int from = index(QStringLiteral("fromColumn"), QStringLiteral("fromRow"));
    const int to = index(QStringLiteral("toColumn"), QStringLiteral("toRow"));
    // move there, swapping with the computer already in that place
    if (from == to || !m_serverConfig.moveComputer(from, to))
      return;
    m_serverConfig.commit();
    Settings::save();
    updatePanel();
    // the server takes the new arrangement without dropping the clients
    m_coreProcess.reloadConfig();
#ifdef Q_OS_MACOS
  } else if (name == QStringLiteral("setScreenUnlockPassword")) {
    // the client types it into its lock screen after Touch ID on the server
    QString error;
    auto password = arguments.value(QStringLiteral("password")).toString();
    m_screenUnlockError = screenunlock::storePassword(password, error) ? QString() : error;
    password.fill(QChar(u'\0'));
    updatePanel();
  } else if (name == QStringLiteral("removeScreenUnlockPassword")) {
    screenunlock::removePassword();
    m_screenUnlockError.clear();
    updatePanel();
#endif
  } else if (name == QStringLiteral("restart")) {
    resetCore();
  } else if (name == QStringLiteral("quit")) {
    quit();
  }
}
