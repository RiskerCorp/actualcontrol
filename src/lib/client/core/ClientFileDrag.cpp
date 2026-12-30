/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2025 - 2026 Deskflow Developers
 * SPDX-FileCopyrightText: (C) 2012 - 2016, 2026 Synergy App Ltd
 * SPDX-FileCopyrightText: (C) 2002 Chris Schoeneman
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 * Orbit modifications: 2026-11-01 by Lucas Magotteaux; see NOTICE.md.
 */

// Client: file drags from and to the server

#include "client/core/Client.h"

#include "arch/Arch.h"
#include "base/Log.h"
#include "client/proxy/ServerProxy1_9.h"
#include "deskflow/Computer.h"

//
// file drag and drop
//

using deskflow::filedrag::CancelReason;
using deskflow::filedrag::FileDragReceiver;

void Client::fileDragBegin(uint32_t transferId, const std::string &manifest, bool preparing)
{
  if (!m_fileDragReceiver) {
    FileDragReceiver::refuse(transferId, m_server, CancelReason::Refused);
    return;
  }
  // the manifest can arrive just after enter (the server builds it in the
  // background); if the button was already released there is nothing to drag
  if (m_active && m_mouseUpSinceEnter) {
    LOG_INFO("file drag: button released before the drag could start");
    FileDragReceiver::refuse(transferId, m_server, CancelReason::Dropped);
    return;
  }
  // normally the server enters first and we start right away
  if (m_fileDragReceiver->begin(transferId, manifest, m_server, preparing) && m_active) {
    m_fileDragReceiver->startDrag();
  }
}

void Client::fileDragManifest(uint32_t transferId, const std::string &manifest)
{
  if (m_fileDragReceiver) {
    m_fileDragReceiver->completeManifest(transferId, manifest, m_server);
  }
}

void Client::fileDragData(uint32_t transferId, uint32_t index, const std::string &data)
{
  if (m_fileDragReceiver) {
    m_fileDragReceiver->data(transferId, index, data);
  }
}

void Client::fileDragFileEnd(uint32_t transferId, uint32_t index)
{
  if (m_fileDragReceiver) {
    m_fileDragReceiver->fileEnd(transferId, index);
  }
}

void Client::fileDragCancelled(uint32_t transferId, uint8_t reason)
{
  if (m_fileDragReceiver) {
    m_fileDragReceiver->cancelled(transferId, reason);
  }
}

void Client::updateFileDragState(bool force)
{
  if (m_server == nullptr) {
    return;
  }
  // reading the drag pasteboard costs an IPC: at most a few times a second
  const double now = Arch::time();
  if (!force && now - m_fileDragCheckedAt < 0.15) {
    return;
  }
  m_fileDragCheckedAt = now;

  std::vector<std::string> paths;
  const bool dragging = m_leftButtonDown && m_computer->getDraggedFiles(paths);
  if (dragging != m_fileDragReported) {
    m_fileDragReported = dragging;
    if (dragging) {
      LOG_INFO("file drag: dragging %zu item(s) here", paths.size());
    }
    m_server->sendFileDragState(dragging);
  }
}

void Client::fileDragReturn()
{
  // DGRT precedes enter on the same stream. Keep the paths until then so
  // the helper starts under the new cursor position, using the real files.
  m_fileDragReturning = !m_fileDragOutPaths.empty();
  LOG_INFO("file drag: original drag returns from the server");
}

void Client::fileDragHandOver()
{
  std::vector<std::string> paths;
  const bool dragging = m_leftButtonDown && m_computer->getDraggedFiles(paths);
  m_fileDragReported = false;
  if (!dragging) {
    // the server handed us its drag and the cursor goes back before the drop:
    // the server drags its own files again, so just end the drag here
    if (m_fileDragReceiver && m_fileDragReceiver->abortUndropped()) {
      LOG_INFO("file drag: the drag goes back to the server");
      m_computer->cancelLocalDrag();
      m_computer->mouseUp(kButtonLeft);
      return;
    }
    LOG_INFO("file drag: server asked for files, but no file drag is in progress");
    if (m_server != nullptr) {
      m_server->sendFileDragState(false);
    }
    return;
  }

  LOG_INFO("file drag: handing %zu item(s) over to the server", paths.size());
  // end the drag here: cancel it, then release the button the server pressed
  m_computer->cancelLocalDrag();
  m_computer->mouseUp(kButtonLeft);
  m_leftButtonDown = false;
  m_fileDragOutPaths.clear();
  if (m_server == nullptr || !m_server->startFileDrag(paths)) {
    LOG_WARN("file drag: nothing could be sent");
  } else {
    m_fileDragOutPaths = std::move(paths);
  }
}
