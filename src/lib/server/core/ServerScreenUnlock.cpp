/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers.
 * SPDX-FileCopyrightText: (C) 2012 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

// Server: unlocking clients with Touch ID or with the server

#include "server/core/Server.h"

#include "deskflow/ScreenUnlock.h"

#include "arch/Arch.h"
#include "base/Log.h"
#include "deskflow/Computer.h"
#include "server/PrimaryClient.h"

#include <ctime>

using namespace deskflow::server;

void Server::clientScreenLockChanged(BaseClientProxy *client)
{
  if (m_screenUnlockFor == client && client->screenUnlockToken() != m_screenUnlockToken) {
    // unlocked meanwhile (typed there), or locked again: the prompt is stale
    LOG_DEBUG("screen unlock: \"%s\" changed, dismissing Touch ID", getName(client).c_str());
    m_screenUnlockFor = nullptr;
    m_screenUnlockToken.clear();
    m_primaryClient->getComputer()->cancelUserAuthentication();
  }
}

void Server::requestScreenUnlock(BaseClientProxy *client)
{
  if (m_serverLocked) {
    // the prompt can't show behind this computer's lock screen; unlocking
    // this computer unlocks the client (checkServerLock)
    return;
  }
  const auto token = client->screenUnlockToken();
  if (token.empty() || token == m_screenUnlockUsedToken ||
      (m_screenUnlockFor == client && m_screenUnlockToken == token)) {
    return;
  }
  const auto name = getName(client);
  // macOS shows: "<app> is trying to unlock <name>."
  const auto request = m_primaryClient->getComputer()->requestUserAuthentication("unlock " + name);
  if (request == 0) {
    LOG_INFO("screen unlock: \"%s\" is locked, but Touch ID is not available here", name.c_str());
    return;
  }
  LOG_INFO("screen unlock: asking for Touch ID to unlock \"%s\"", name.c_str());
  m_screenUnlockFor = client;
  m_screenUnlockToken = token;
  m_screenUnlockRequest = request;
}

void Server::checkServerLock()
{
  const bool locked = m_primaryClient->getComputer()->isScreenLocked();
  if (locked == m_serverLocked) {
    return;
  }
  m_serverLocked = locked;
  if (locked) {
    LOG_DEBUG("screen unlock: this computer is locked");
    // nobody can answer a prompt behind the lock screen
    if (m_screenUnlockFor != nullptr) {
      m_screenUnlockFor = nullptr;
      m_screenUnlockToken.clear();
      m_primaryClient->getComputer()->cancelUserAuthentication();
    }
    return;
  }

  // The user just unlocked this computer at its lock screen (Touch ID, often
  // with the cursor on a locked client): unlock that client too, as a Touch
  // ID here would. The screen saver brings the cursor back here, so the
  // client it was on before counts.
  BaseClientProxy *client = m_active;
  if (client == m_primaryClient && m_activeSaver != nullptr) {
    client = m_activeSaver;
  }
  if (client == nullptr || client == m_primaryClient) {
    LOG_DEBUG("screen unlock: this computer is unlocked");
    return;
  }
  const auto token = client->screenUnlockToken();
  if (token.empty() || token == m_screenUnlockUsedToken) {
    LOG_DEBUG("screen unlock: this computer is unlocked");
    return;
  }
  LOG_INFO("screen unlock: this computer was unlocked with the cursor on \"%s\", unlocking it too", getName(client).c_str());
  if (m_screenUnlockFor != nullptr) {
    m_screenUnlockFor = nullptr;
    m_screenUnlockToken.clear();
    m_primaryClient->getComputer()->cancelUserAuthentication();
  }
  m_screenUnlockUsedToken = token;
  client->unlockScreen(token);
}

void Server::handleUserAuthenticated(const Event &event)
{
  const auto *data = dynamic_cast<const deskflow::screenunlock::UserAuthenticationData *>(event.getDataObject());
  if (data == nullptr || data->m_request != m_screenUnlockRequest || m_screenUnlockFor == nullptr) {
    return;
  }
  auto *client = m_screenUnlockFor;
  const auto token = m_screenUnlockToken;
  m_screenUnlockFor = nullptr;
  m_screenUnlockToken.clear();
  if (!data->m_success) {
    LOG_INFO("screen unlock: Touch ID was not confirmed");
    // moving on the locked client asks again, but not right away
    m_screenUnlockMoveRetryAt = Arch::time() + kScreenUnlockMoveRetryDelay;
    return;
  }
  if (client->screenUnlockToken() != token) {
    LOG_INFO("screen unlock: \"%s\" is no longer locked", getName(client).c_str());
    return;
  }
  LOG_INFO("screen unlock: unlocking \"%s\"", getName(client).c_str());
  // a token is used once: until the client sends its new state, a mouse move
  // there must not ask again
  m_screenUnlockUsedToken = token;
  client->unlockScreen(token);
}
