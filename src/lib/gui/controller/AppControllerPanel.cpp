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

// AppController: the menu bar panel

#include "AppController.h"

#include "common/Settings.h"
#include "gui/ActualControlDiscovery.h"
#include "gui/ActualControlPanel.h"
#include "gui/ActualControlRemoteControl.h"
#include "gui/OSXScreenUnlockPassword.h"
#include "gui/core/ConnectionStatus.h"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QTimer>

#include <algorithm>

using namespace deskflow::gui;

namespace {

//! As in ScreenCorner.swift
const QHash<QString, ComputerConfig::SwitchCorner> kCornerNames = {
    {QStringLiteral("topLeft"), ComputerConfig::SwitchCorner::TopLeft},
    {QStringLiteral("topRight"), ComputerConfig::SwitchCorner::TopRight},
    {QStringLiteral("bottomLeft"), ComputerConfig::SwitchCorner::BottomLeft},
    {QStringLiteral("bottomRight"), ComputerConfig::SwitchCorner::BottomRight},
};

QJsonArray deadCorners(const Computer &computer)
{
  QJsonArray names;
  for (const auto [name, corner] : kCornerNames.asKeyValueRange()) {
    if (computer.isDeadCorner(corner))
      names.append(name);
  }
  return names;
}

} // namespace

void AppController::updatePanel()
{
  // coalesce: many changes come together
  if (m_panelUpdatePending || !m_panel)
    return;
  m_panelUpdatePending = true;
  QTimer::singleShot(0, this, &AppController::sendPanelState);
}

void AppController::sendPanelState()
{
  m_panelUpdatePending = false;
  using Phase = ConnectionStatus::Phase;

  QJsonObject state;
  const auto mode = m_coreProcess.mode();
  state[QStringLiteral("mode")] = mode == CoreMode::Server   ? QStringLiteral("server")
                                  : mode == CoreMode::Client ? QStringLiteral("client")
                                                             : QStringLiteral("none");
  switch (m_status->phase()) {
  case Phase::Idle:
    state[QStringLiteral("phase")] = QStringLiteral("idle");
    break;
  case Phase::Waiting:
    state[QStringLiteral("phase")] = QStringLiteral("waiting");
    break;
  case Phase::Connecting:
    state[QStringLiteral("phase")] = QStringLiteral("connecting");
    break;
  case Phase::Connected:
    state[QStringLiteral("phase")] = QStringLiteral("connected");
    break;
  }
  state[QStringLiteral("statusText")] = m_status->text();
  state[QStringLiteral("animatedMenuBarIcon")] = Settings::value(Settings::Gui::AnimatedMenuBarIcon).toBool();

  state[QStringLiteral("server")] = QJsonObject{
      {QStringLiteral("trackpadGestures"), Settings::value(Settings::Server::TrackpadGestures).toBool()},
      {QStringLiteral("fileDragDrop"), Settings::value(Settings::Server::EnableFileDragDrop).toBool()},
      {QStringLiteral("clipboard"), Settings::value(Settings::Server::EnableClipboard).toBool()},
      {QStringLiteral("touchIdInMenuBar"), Settings::value(Settings::Server::TouchIdInMenuBar).toBool()},
  };
  const auto host = serverAddress();
  QJsonObject client{
      {QStringLiteral("host"), host},
  };
  client[QStringLiteral("screenUnlock")] = screenunlock::hasPassword();
  client[QStringLiteral("scrollSpeed")] = Settings::value(Settings::Client::YScrollScale).toDouble();
  if (!m_screenUnlockError.isEmpty())
    client[QStringLiteral("screenUnlockError")] = m_screenUnlockError;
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
    // servers to use; a server also lists the clients to ask, but not the
    // computers connected to it already
    if (mode == CoreMode::Server ? m_connectedClients.contains(server.name) : server.isClient)
      continue;
    auto detail = server.host;
    if (!server.addresses.isEmpty())
      detail += QStringLiteral(" (%1)").arg(server.addresses.join(QStringLiteral(", ")));
    servers.append(QJsonObject{
        {QStringLiteral("name"), server.name},
        {QStringLiteral("address"), server.address()},
        {QStringLiteral("detail"), detail},
        {QStringLiteral("canConnect"), server.controlPort != 0},
        {QStringLiteral("isClient"), server.isClient},
        {QStringLiteral("isChanging"), mode == CoreMode::Server && m_modeChanges.contains(server.name)},
    });
    if (!server.isClient && !state.contains(QStringLiteral("selectedServer")) && server.matches(host))
      state[QStringLiteral("selectedServer")] = server.address();
  }
  state[QStringLiteral("servers")] = servers;
  if (!m_connectClientAddress.isEmpty()) {
    QJsonObject request{{QStringLiteral("address"), m_connectClientAddress}};
    if (!m_connectClientError.isEmpty())
      request[QStringLiteral("error")] = m_connectClientError;
    using actualcontrol::remote::Ask;
    switch (m_connectClientAsk) {
    case Ask::Nothing:
      break;
    case Ask::Code:
      request[QStringLiteral("ask")] = QStringLiteral("code");
      request[QStringLiteral("wrongCodes")] = m_connectClientWrongCodes;
      break;
    case Ask::LeaveServer:
      request[QStringLiteral("ask")] = QStringLiteral("leaveServer");
      request[QStringLiteral("server")] = m_connectClientServer;
      break;
    case Ask::StopSharing:
      request[QStringLiteral("ask")] = QStringLiteral("stopSharing");
      break;
    }
    state[QStringLiteral("connectRequest")] = request;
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
        {QStringLiteral("deadCorners"), deadCorners(computer)},
    });
  }
  state[QStringLiteral("arrangement")] = QJsonObject{
      {QStringLiteral("columns"), columns},
      {QStringLiteral("rows"), rows},
      {QStringLiteral("computers"), computers},
  };

  m_panel->setState(state);
}

void AppController::handlePanelAction(const QString &name, const QJsonObject &arguments)
{
  if (name == QStringLiteral("useThisMac")) {
    if (m_coreProcess.mode() != CoreMode::Server)
      setMode(CoreMode::Server);
  } else if (name == QStringLiteral("setOption")) {
    static const QHash<QString, QString> keys = {
        {QStringLiteral("trackpadGestures"), Settings::Server::TrackpadGestures},
        {QStringLiteral("fileDragDrop"), Settings::Server::EnableFileDragDrop},
        {QStringLiteral("clipboard"), Settings::Server::EnableClipboard},
        {QStringLiteral("touchIdInMenuBar"), Settings::Server::TouchIdInMenuBar},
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
    useServer(arguments.value(QStringLiteral("address")).toString().trimmed());
  } else if (name == QStringLiteral("connectClient")) {
    connectClient(arguments.value(QStringLiteral("address")).toString());
  } else if (name == QStringLiteral("answerConnectClient")) {
    answerConnectClient(arguments.value(QStringLiteral("code")).toString());
  } else if (name == QStringLiteral("cancelConnectClient")) {
    cancelConnectClient();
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
  } else if (name == QStringLiteral("setDeadCorner")) {
    const auto corner = kCornerNames.constFind(arguments.value(QStringLiteral("corner")).toString());
    if (corner == kCornerNames.cend() ||
        !m_serverConfig.setDeadCorner(
            arguments.value(QStringLiteral("computer")).toString(), *corner,
            arguments.value(QStringLiteral("value")).toBool()
        ))
      return;
    m_serverConfig.commit();
    Settings::save();
    updatePanel();
    m_coreProcess.reloadConfig();
  } else if (name == QStringLiteral("setScrollSpeed")) {
    const auto speed = arguments.value(QStringLiteral("value")).toDouble();
    if (speed <= 0)
      return;
    Settings::setValue(Settings::Client::YScrollScale, speed);
    Settings::setValue(Settings::Client::XScrollScale, speed);
    Settings::save();
    updatePanel();
    m_coreProcess.reloadConfig();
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
  } else if (name == QStringLiteral("restart")) {
    restartCore();
  } else if (name == QStringLiteral("quit")) {
    m_panel->hide();
    QCoreApplication::quit();
  }
}
