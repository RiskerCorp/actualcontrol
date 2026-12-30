/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 Deskflow Developers.
 * SPDX-FileCopyrightText: (C) 2012 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

// Server: file drags across an edge

#include "server/core/Server.h"

#include "base/Log.h"
#include "server/PrimaryClient.h"

using namespace deskflow::server;

bool Server::canHandOverFileDrag(BaseClientProxy *dst)
{
  m_fileDragPaths.clear();
  m_fileDragReturnFrom = nullptr;
  m_fileDragBack = false;
  if (!m_enableFileDrag || dst == nullptr) {
    return false;
  }

  if (m_active != m_primaryClient && dst == m_primaryClient) {
    if (isLockedToComputerServer()) {
      return false;
    }
    // our own drag, handed to this client, comes back before the drop
    if (m_active == m_fileDragOutTo) {
      LOG_INFO("file drag: the drag handed to \"%s\" comes back", getName(m_active).c_str());
      m_fileDragBack = true;
      return true;
    }
    // client -> server: the client reported a file drag and the cursor heads back here
    if (!m_active->isDraggingFiles()) {
      return false;
    }
    LOG_INFO("file drag: \"%s\" drags files towards this computer", getName(m_active).c_str());
    m_fileDragReturnFrom = m_active;
    return true;
  }

  if (m_active != m_primaryClient || dst == m_primaryClient) {
    return false;
  }
  // scroll lock (or the default lock state) always wins
  if (isLockedToComputerServer() || !dst->supportsFileDrag()) {
    return false;
  }
  if (dst == m_fileDragInFrom && dst->supportsFileDragReturn()) {
    LOG_INFO("file drag: returning the original drag to \"%s\"", getName(dst).c_str());
    m_fileDragBack = true;
    return true;
  }
  std::vector<std::string> paths;
  if (!m_primaryClient->getDraggedFiles(paths)) {
    return false;
  }
  LOG_INFO("file drag: %zu item(s) dragged towards \"%s\"", paths.size(), getName(dst).c_str());
  m_fileDragPaths = std::move(paths);
  return true;
}

void Server::fileDragIncoming(
    deskflow::filedrag::FileDragRemote *remote, uint32_t transferId, const std::string &manifest, bool preparing
)
{
  using deskflow::filedrag::CancelReason;
  using deskflow::filedrag::FileDragReceiver;

  // only right after a hand over, while the user still holds the button here
  const bool expected = m_fileDragReturnExpected && m_active == m_primaryClient && m_enableFileDrag;
  m_fileDragReturnExpected = false;
  if (!expected || m_fileDragReturnReleased) {
    LOG_INFO("file drag: not expecting files now, refusing transfer %u", transferId);
    FileDragReceiver::refuse(transferId, remote, expected ? CancelReason::Dropped : CancelReason::Refused);
    return;
  }
  if (m_fileDragReceiver->begin(transferId, manifest, remote, preparing)) {
    m_fileDragReceiver->startDrag();
  }
}
