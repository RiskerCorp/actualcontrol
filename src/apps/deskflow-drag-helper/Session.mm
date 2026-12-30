/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Lucas Magotteaux
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit file added: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

#import "Session.h"

#include <map>

namespace draghelper {

namespace {

// any thread: every drag whose files are not all delivered yet
std::mutex s_sessionMutex;
std::map<uint32_t, std::shared_ptr<Session>> s_sessions;

} // namespace

void addSession(const std::shared_ptr<Session> &session)
{
  std::scoped_lock lock(s_sessionMutex);
  s_sessions[session->transferId] = session;
}

std::shared_ptr<Session> findSession(uint32_t transferId)
{
  std::scoped_lock lock(s_sessionMutex);
  const auto it = s_sessions.find(transferId);
  return it == s_sessions.end() ? nullptr : it->second;
}

void removeSession(uint32_t transferId)
{
  std::scoped_lock lock(s_sessionMutex);
  s_sessions.erase(transferId);
}

} // namespace draghelper
